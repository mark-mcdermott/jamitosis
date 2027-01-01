#pragma once
#include "Hardware.h"

namespace jam {
struct ConsoleStyle : Hardware
{
    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           Slider::SliderStyle, Slider& slider) override
    {
        const float cx = x + w/2.0f;
        g.setFont (FontOptions (10.5f));
        for (int db : {6, 0, -3, -6, -12, -18, -24, -36, -48, -80})
        {
            if (db > slider.getMaximum()) continue;
            float tick = y + h * (1 - (float) slider.valueToProportionOfLength (db));
            g.setColour (db == 0 ? ivory : Colour (0xff90999a));
            g.drawHorizontalLine (roundToInt (tick), cx-20, cx+20);
            g.drawText (db == -80 ? "off" : String (db), 0,roundToInt (tick)-7,23,14, Justification::centredRight);
        }
        g.setColour (Colour (0xff595b59));
        g.fillRoundedRectangle (cx-4, y-3.f, 8, h+7.f, 3);
        g.setColour (Colour (0xff06080a));
        g.fillRoundedRectangle (cx-4, y-4.f, 8, h+7.f, 3);
        g.setColour (Colour (0xaa000000));
        g.fillRoundedRectangle (cx-17,pos-13,36,34,4);
        shade (g,{cx-17,pos-15,34,30},Colour (0xffedeade),Colour (0xff535352),3);
        shade (g,{cx-16,pos-12,32,23},Colour (0xff777878),Colour (0xfff4f0e8),2);
        for (int i : {-9,-6,6,9})
        {
            g.setColour (Colour (0x88616161));
            g.drawHorizontalLine (roundToInt (pos)+i,cx-13,cx+13);
        }
        g.setColour (Colour (0xff111416));
        g.fillRect (cx-17,pos-1.5f,34.f,3.f);
    }
};

struct ConsoleBoard : Component
{
    ConsoleStyle& style;
    explicit ConsoleBoard (ConsoleStyle& s) : style (s) {}
    void paint (Graphics& g) override
    {
        g.fillAll (Colour (0xff090b0e));
        for (int x : {0, getWidth()-19})
        {
            g.drawImage (style.wood,x,0,19,getHeight(),x ? 70 : 255,0,30,600);
            for (int y : {15,getHeight()-16})
            {
                g.setColour (Colour (0xff121313));
                g.fillEllipse (x+5.f,y-4.f,9,9);
                g.setColour (Colour (0xff858284));
                g.drawLine (x+7.f,y+3.f,x+12.f,y-2.f,1.3f);
            }
        }
    }
};

struct Strip : Component, Timer
{
    ConsoleStyle& style;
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
    static constexpr int width = 184, height = 664;

    Strip (ConsoleStyle& theme, Session& s, Slider& main, Slot* slot, bool effect)
        : style (theme), session (s), masterGain (main), mix (slot ? slot->mix : s.rack->master),
          title (slot ? slot->title() : "MASTER"), master (! slot), fx (effect),
          accent (master ? 0xffffc470 : fx ? 0xff9ebdff : 0xff80e7bc)
    {
        auto dial = [this] (Slider& k, std::atomic<float>& param, double min, double max, double reset,
                            String label, String suffix)
        {
            addAndMakeVisible (k);
            k.setName (label.toUpperCase());
            k.setScrollWheelEnabled (false);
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
        fader.setScrollWheelEnabled (false);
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
        repaint (102, 422, 76, 227);
    }

    void resized() override
    {
        route.setBounds (15, 43, 154, 27);
        int y = 76;
        for (auto* k : {&high, &mid, &frequency, &low, &pan, &send})
        {
            k->setBounds (48, y, 130, 49);
            y += 49;
        }
        eq.setBounds (14, 386, 52, 28);
        mute.setBounds (72, 386, master ? 98 : 46, 28);
        solo.setBounds (124, 386, 46, 28);
        fader.setBounds (8, 432, 94, 218);
    }

    void paint (Graphics& g) override
    {
        style.plate (g, {1,0,width-2,height});
        g.setColour (accent);
        g.fillRect (2,1,width-4,3);
        g.setColour (Colour (0xff081011));
        g.fillRoundedRectangle (10,10,width-20,28,3);
        g.setColour (accent);
        g.setFont (FontOptions (15,Font::bold));
        g.drawFittedText (title,14,10,width-28,28,Justification::centred,1);
        g.setFont (FontOptions (12, Font::bold));
        if (! fx) g.drawText (master ? "STEREO OUT" : "DRY SIGNAL",0,43,width,27,Justification::centred);
        g.setColour (Colour (0xaa070909));
        for (int y : {73,272,421}) g.drawHorizontalLine (y,9,width-9);
        for (auto* k : {&high, &mid, &frequency, &low, &pan, &send})
        {
            if (! k->isVisible()) continue;
            g.setColour (style.ivory);
            g.drawText (k->getName(), 10, k->getY(), 39,49,Justification::centredLeft);
            g.setColour (Colour (0x80050a0d));
            g.fillRoundedRectangle (103,k->getY()+13.f,74,23,3);
        }
        if (send.isVisible())
        {
            g.setColour (accent);
            g.drawText ("Set plug-in to 100% wet",0,369,width,15,Justification::centred);
        }
        else
        {
            g.setColour (Colour (0xff080b0e));
            for (int i = 0; i < 12; ++i) g.fillRoundedRectangle (27+i*11.f,339,5,21,2);
        }
        g.setColour (Colour (0xff070d0e));
        g.fillRoundedRectangle (104,433,67,214,4);
        for (int c : {0,1})
        {
            const float db = Decibels::gainToDecibels (levels[c], -60.f);
            for (int i = 0; i < 30; ++i)
            {
                Colour led (i >= 29 ? 0xffff695e : i >= 24 ? 0xffffc470 : 0xff80e7bc);
                g.setColour (db > -60 + i*2 ? led : led.withAlpha (.13f));
                g.fillRect (111+14*c,616-6*i,11,4);
            }
        }
        g.setColour (clip ? Colour (0xffff695e) : Colour (0xffa5b2b5));
        g.drawText (clip ? "CLIP" : "L    R",106,624,39,20,Justification::centred);
        g.setFont (FontOptions (11));
        for (int db : {0,-12,-24,-36,-48,-60})
            g.drawText (String (db),139,435-db*3,28,14,Justification::centred);
    }
};

struct Mixer : DocumentWindow
{
    Session& session;
    Slider& gain;
    ConsoleStyle style;
    ConsoleBoard board {style};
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

    void refreshTitle()
    {
        if (strips.size() < 2 || session.rack->slots.empty()) return;
        strips[0]->title = session.rack->slots.front().title();
        strips[0]->repaint();
    }

    void rebuild()
    {
        strips.clear();
        auto add = [&] (Slot* slot, bool effect)
        {
            auto* strip = strips.add (new Strip (style, session, gain, slot, effect));
            board.addAndMakeVisible (strip);
            strip->setTopLeftPosition (20 + (strips.size()-1)*Strip::width, 3);
        };
        for (auto& slot : session.rack->slots) add (&slot, &slot != &session.rack->slots.front());
        add (nullptr, false);
        board.setSize (40 + strips.size()*Strip::width, Strip::height + 6);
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
