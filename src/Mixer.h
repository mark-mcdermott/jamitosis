#pragma once
#include "Session.h"

namespace jam {
struct ConsoleStyle : LookAndFeel_V4
{
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float position,
                           float start, float end, Slider& slider) override
    {
        const float cx = x + w * 0.5f, cy = y + h * 0.5f;
        const float r = jmin (w, h) * 0.41f;
        const float angle = start + position * (end - start);
        auto colour = slider.findColour (Slider::rotarySliderFillColourId);
        for (bool active : {false, true})
        {
            Path arc;
            arc.addCentredArc (cx, cy, r, r, 0, start, active ? angle : end, true);
            g.setColour (active ? colour : Colour (0xff101318));
            g.strokePath (arc, PathStrokeType (2.5f));
        }
        g.setGradientFill (ColourGradient (Colour (0xff596574), cx, cy-r, Colour (0xff1a2028), cx, cy+r, false));
        g.fillEllipse (cx-r+3, cy-r+3, 2*r-6, 2*r-6);
        g.setColour (Colours::white);
        g.drawLine (cx, cy, cx + std::sin (angle)*(r-4), cy - std::cos (angle)*(r-4), 2);
    }

    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           Slider::SliderStyle, Slider& slider) override
    {
        const float cx = x + w/2.0f;
        for (int db : {0, -6, -12, -24, -48, -80})
        {
            float tick = y + h * (1 - (float) slider.valueToProportionOfLength (db));
            g.setColour (db == 0 ? Colours::white : Colour (0xff637080));
            g.drawHorizontalLine (roundToInt (tick), cx-24, cx+24);
        }
        g.setColour (Colour (0xff101318));
        g.fillRoundedRectangle (cx-3, (float) y, 6, (float) h, 3);
        g.setGradientFill (ColourGradient (Colour (0xff758294), cx, pos-10, Colour (0xff303944), cx, pos+10, false));
        g.fillRoundedRectangle (cx-15, pos-10, 30, 20, 3);
        g.setColour (slider.findColour (Slider::trackColourId));
        g.fillRect (cx-15, pos-1, 30.f, 2.f);
    }
};

struct Strip : Component, Timer
{
    Session& session;
    Slider& masterGain;
    std::shared_ptr<Mix> mix;
    String title;
    bool master, fx;
    Colour accent;
    Slider high, mid, frequency, low, pan, send, fader;
    TextButton eq {"EQ"}, mute {"M"}, solo {"S"};
    ComboBox route;
    float levels[2] {};
    int clip = 0;
    static constexpr int width = 162, height = 570;

    Strip (Session& s, Slider& main, Slot* slot, bool effect)
        : session (s), masterGain (main), mix (slot ? slot->mix : s.rack->master),
          title (slot ? slot->desc.name : "MASTER"), master (! slot), fx (effect),
          accent (master ? 0xffffc470 : fx ? 0xff9ebdff : 0xff80e7bc)
    {
        auto dial = [this] (Slider& k, std::atomic<float>& param, double min, double max, double reset,
                            String label, String suffix)
        {
            addAndMakeVisible (k);
            k.setName (label);
            k.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (Slider::TextBoxRight, false, 76, 21);
            k.setRange (min, max, min == -1 ? 0.01 : min > 0 ? 1 : 0.1);
            k.setDoubleClickReturnValue (true, reset);
            k.setTextValueSuffix (suffix);
            k.setColour (Slider::rotarySliderFillColourId, accent);
            k.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
            k.setValue (param.load(), dontSendNotification);
            k.onValueChange = [&param, &k] { param = (float) k.getValue(); };
        };
        dial (high, mix->high, -15, 15, 0, "High", " dB");
        dial (mid, mix->mid, -15, 15, 0, "Mid", " dB");
        dial (frequency, mix->freq, 100, 8000, 1000, "Freq", " Hz");
        frequency.setSkewFactorFromMidPoint (1000);
        dial (low, mix->low, -15, 15, 0, "Low", " dB");
        dial (pan, mix->pan, -1, 1, 0, "Pan", "");
        dial (send, mix->send, -80, 0, -12, "Send", " dB");
        send.setVisible (fx && mix->parallel);

        for (auto* button : {&eq, &mute, &solo})
        {
            addAndMakeVisible (button);
            button->setClickingTogglesState (true);
            button->setColour (TextButton::buttonOnColourId, button == &mute ? Colour (0xffff847e) : accent);
            button->setColour (TextButton::textColourOnId, Colour (0xff161a20));
        }
        eq.setToggleState (mix->eq.load(), dontSendNotification);
        mute.setToggleState (mix->mute, dontSendNotification);
        solo.setToggleState (mix->solo, dontSendNotification);
        solo.setVisible (! master);
        eq.onClick = [this] { mix->eq = eq.getToggleState(); };
        mute.onClick = [this] { mix->mute = mute.getToggleState(); session.rack->wire(); };
        solo.onClick = [this] { mix->solo = solo.getToggleState(); session.rack->wire(); };
        if (fx)
        {
            addAndMakeVisible (route);
            route.addItem ("Insert", 1);
            route.addItem ("Send / return", 2);
            route.setSelectedId (mix->parallel ? 2 : 1, dontSendNotification);
            route.onChange = [this]
            {
                mix->parallel = route.getSelectedId() == 2;
                send.setVisible (mix->parallel);
                session.rack->wire();
                repaint();
            };
        }
        addAndMakeVisible (fader);
        fader.setSliderStyle (Slider::LinearVertical);
        fader.setRange (-80, master ? 0 : 6, 0.1);
        fader.setSkewFactorFromMidPoint (-15);
        fader.setDoubleClickReturnValue (true, 0);
        fader.setColour (Slider::trackColourId, accent);
        fader.setTextBoxStyle (Slider::TextBoxBelow, false, 78, 22);
        fader.setTextValueSuffix (" dB");
        fader.setValue (master ? masterDb() : mix->db.load(), dontSendNotification);
        fader.onValueChange = [this]
        {
            auto value = (float) fader.getValue();
            if (master) masterGain.setValue (100 * Decibels::decibelsToGain (value, -80.f), sendNotificationSync);
            else mix->db = value;
        };
        setSize (width, height);
        startTimerHz (25);
    }

    float masterDb() const { return Decibels::gainToDecibels (session.player.gain.load(), -80.f); }

    void timerCallback() override
    {
        if (! isShowing()) return;
        auto sync = [] (Slider& knob, float value)
        {
            if (! knob.isMouseButtonDown() && ! knob.hasKeyboardFocus (true))
                knob.setValue (value, dontSendNotification);
        };
        sync (high, mix->high);
        sync (mid, mix->mid);
        sync (frequency, mix->freq);
        sync (low, mix->low);
        sync (pan, mix->pan);
        sync (send, mix->send);
        if (! master) sync (fader, mix->db);
        if (master && ! fader.isMouseButtonDown())
            fader.setValue (masterDb(), dontSendNotification);
        auto& meter = master ? session.player.meter : mix->meter;
        if (clip) --clip;
        for (int c = 0; c < 2; ++c)
        {
            levels[c] = jmax (levels[c] * 0.84f, meter.peak[c].exchange (0));
            if (levels[c] >= 1) clip = 35;
        }
        repaint (92, 359, 65, 196);
    }

    void resized() override
    {
        route.setBounds (12, 37, 138, 25);
        int y = 68;
        for (auto* k : {&high, &mid, &frequency, &low, &pan, &send})
        {
            k->setBounds (40, y, 120, 40);
            y += 41;
        }
        eq.setBounds (12, 323, 48, 26);
        mute.setBounds (66, 323, 39, 26);
        solo.setBounds (111, 323, 39, 26);
        fader.setBounds (10, 360, 81, 194);
    }

    void paint (Graphics& g) override
    {
        g.setColour (Colour (master ? 0xff292933 : 0xff232933));
        g.fillRoundedRectangle (2, 3, width-4, height-6, 8);
        g.setColour (accent);
        g.setFont (FontOptions (15, Font::bold));
        g.drawFittedText (title, 10, 7, 142, 27, Justification::centred, 1);
        g.setFont (FontOptions (13));
        if (! fx) g.drawText (master ? "Stereo out" : "Dry signal", 10, 37, 142, 25, Justification::centred);
        g.setColour (Colour (0xffc5ccd7));
        for (auto* k : {&high, &mid, &frequency, &low, &pan, &send})
            if (k->isVisible()) g.drawText (k->getName(), 10, k->getY(), 35, 40, Justification::centredLeft);
        if (send.isVisible())
            g.drawText ("Set plug-in to 100% wet", 4, 307, 154, 15, Justification::centred);
        for (int c = 0; c < 2; ++c)
        {
            float db = Decibels::gainToDecibels (levels[c], -60.f);
            for (int i = 0; i < 30; ++i)
            {
                Colour colour (i >= 29 ? 0xffff695e : i >= 24 ? 0xffffc470 : 0xff80e7bc);
                g.setColour (db > -60 + i * 2 ? colour : Colour (0xff10151a));
                g.fillRect (98 + 12*c, 517 - 5*i, 9, 4);
            }
        }
        g.setColour (clip ? Colour (0xffff695e) : Colour (0xff8895a5));
        g.drawText (clip ? "CLIP" : "L   R", 92, 530, 50, 24, Justification::centred);
        for (int db : {0, -12, -24, -36, -48, -60})
            g.drawText (String (db), 122, 363 - db*5/2, 32, 16, Justification::centred);
    }
};

struct Mixer : DocumentWindow
{
    Session& session;
    Slider& gain;
    ConsoleStyle style;
    Component board;
    OwnedArray<Strip> strips;

    Mixer (Session& s, Slider& main)
        : DocumentWindow ("Jamitosis  /  Mixer", Colour (0xff14171c), closeButton),
          session (s), gain (main)
    {
        setUsingNativeTitleBar (true);
        board.setLookAndFeel (&style);
        auto* viewport = new Viewport();
        viewport->setViewedComponent (&board, false);
        setContentOwned (viewport, false);
        rebuild();
    }
    ~Mixer() override { clearContentComponent(); board.setLookAndFeel (nullptr); }

    void rebuild()
    {
        strips.clear();
        auto add = [&] (Slot* slot, bool effect)
        {
            auto* strip = strips.add (new Strip (session, gain, slot, effect));
            board.addAndMakeVisible (strip);
            strip->setTopLeftPosition (6 + (strips.size()-1)*Strip::width, 6);
        };
        for (auto& slot : session.rack->slots) add (&slot, &slot != &session.rack->slots.front());
        add (nullptr, false);
        board.setSize (12 + strips.size()*Strip::width, Strip::height + 12);
        auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea.reduced (32);
        int w = jmin (board.getWidth(), area.getWidth());
        setContentComponentSize (w, jmin (area.getHeight(), board.getHeight() + (w < board.getWidth() ? 16 : 0)));
        if (! isVisible()) centreWithSize (getWidth(), getHeight());
    }

    void closeButtonPressed() override
    {
        session.settings->setAttribute ("mixer", false);
        setVisible (false);
    }
};
}
