#pragma once
#include "Session.h"
#include <BinaryData.h>

namespace jam {
struct Hardware : LookAndFeel_V4
{
    Image atlas = ImageCache::getFromMemory (BinaryData::hardware_png, BinaryData::hardware_pngSize);
    Image metal = atlas.getClippedImage ({2, 4, 620, 615});
    Image wood = atlas.getClippedImage ({660, 8, 480, 606});
    Image dial = atlas.getClippedImage ({22, 640, 580, 580}).rescaled (144, 144, Graphics::highResamplingQuality);
    Image jack = atlas.getClippedImage ({661, 652, 552, 552}).rescaled (60, 60, Graphics::highResamplingQuality);
    const Colour mint {0xff88f0ca}, ivory {0xffeee7d5}, amber {0xffffbb66}, blue {0xff99cfff};

    Hardware()
    {
        setColour (TextButton::buttonColourId, Colour (0xff333940));
        setColour (TextButton::buttonOnColourId, mint);
        setColour (TextButton::textColourOnId, Colour (0xff101718));
        setColour (TextButton::textColourOffId, ivory);
        setColour (ComboBox::backgroundColourId, Colour (0xff0a1718));
        setColour (ComboBox::textColourId, mint);
        setColour (ComboBox::outlineColourId, Colour (0xff485258));
        setColour (TextEditor::backgroundColourId, Colour (0xff0e1216));
        setColour (TextEditor::outlineColourId, Colour (0xff43494e));
        setColour (Label::textColourId, ivory);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    }

    static void shade (Graphics& g, Rectangle<float> r, Colour top, Colour bottom, float radius = 0)
    {
        g.setGradientFill (ColourGradient (top, 0, r.getY(), bottom, 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
    }

    void plate (Graphics& g, Rectangle<int> r, int offset = 0)
    {
        g.drawImage (metal, r.getX(), r.getY(), r.getWidth(), r.getHeight(), 0, offset, 620, jmin (600-offset, r.getHeight()*2));
        shade (g, r.toFloat(), Colour (0x66242b31), Colour (0x99101418));
        g.setColour (Colours::white.withAlpha (0.25f));
        g.drawHorizontalLine (r.getY(), (float) r.getX(), (float) r.getRight());
        g.setColour (Colours::black);
        g.drawHorizontalLine (r.getBottom()-1, (float) r.getX(), (float) r.getRight());
    }

    void drawButtonBackground (Graphics& g, Button& b, const Colour& colour, bool hover, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1);
        auto c = colour.brighter (hover ? .14f : 0.f);
        g.setColour (Colour (0xff060709));
        g.fillRoundedRectangle (r.expanded (1), 4);
        shade (g, r, c.brighter (.13f), c.darker (.34f), 3);
        shade (g, r.reduced (1).translated (0, down ? 1.f : -1.f), c.brighter (.07f), c.darker (.12f), 3);
        if (down) { g.setColour (Colour (0x44000000)); g.fillRoundedRectangle (r, 3); }
    }
    Font getTextButtonFont (TextButton&, int h) override { return Font (FontOptions (jmin (14.f, h*.49f), Font::bold)); }

    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float lo, float hi,
                           Slider::SliderStyle type, Slider& slider) override
    {
        if (type != Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider (g,x,y,w,h,pos,lo,hi,type,slider);
            return;
        }
        float cy = y+h*.5f;
        g.setColour (Colour (0xff090c0d));
        g.fillRoundedRectangle ((float) x, cy-4, (float) w, 8, 3);
        g.setColour (mint.darker (.26f));
        g.fillRoundedRectangle ((float) x+1,cy-1.5f,jmax (0.f,pos-x-1),3,1);
        g.setColour (Colour (0xff949899));
        for (int i = 0; i <= 20; ++i)
            g.drawVerticalLine (x+w*i/20,cy+6,cy+(i%5 ? 9 : 12));
        g.setColour (Colour (0xff070809));
        g.fillRoundedRectangle (pos-10,cy-12,21,26,3);
        shade (g, {pos-9,cy-11,18,22}, Colour (0xfff3eee5), Colour (0xff787776), 2);
        g.setColour (Colour (0xff131518));
        g.fillRect (pos-1,cy-11,2.f,22.f);
    }

    static void disc (Graphics& g, const Image& image, float x, float y, float d)
    {
        Graphics::ScopedSaveState save (g);
        Rectangle<float> r (x-d/2, y-d/2, d, d);
        Path circle;
        circle.addEllipse (r);
        g.reduceClipRegion (circle);
        g.drawImage (image, r);
    }

    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& k) override
    {
        float cx = x+w*.5f, cy = y+h*.5f, r = jmin (w,h)*.49f;
        auto accent = k.findColour (Slider::rotarySliderFillColourId);
        for (int i = 0; i <= 20; ++i)
        {
            float a = start + (end-start)*i/20;
            float inner = r - (i%5 == 0 ? 4 : 2);
            g.setColour (i <= pos*20 ? accent : Colour (0xff868887));
            g.drawLine (cx+inner*std::sin (a), cy-inner*std::cos (a), cx+r*std::sin (a), cy-r*std::cos (a), 1.25f);
        }
        r -= 6;
        g.setColour (Colour (0x99000000));
        g.fillEllipse (cx-r-1, cy-r+2, 2*r+3, 2*r+3);
        disc (g, dial, cx, cy, 2*r);
        const auto angle = start + pos*(end-start);
        g.setColour (Colour (0xff131719));
        g.drawLine (cx+r*.29f*std::sin (angle), cy-r*.29f*std::cos (angle),
                    cx+r*.81f*std::sin (angle), cy-r*.81f*std::cos (angle), 2.4f);
    }
};

struct Piano : MidiKeyboardComponent
{

    bool held[128] {};
    void sync (const Player& player)
    {
        if (! isShowing()) return;
        for (int i = 0; i < 128; ++i)
        {
            const bool on = player.held[i].load() != 0;
            if (on == held[i]) continue;
            held[i] = on;
            repaint (getRectangleForKey (i).getSmallestIntegerContainer().expanded (2));
        }
    }
    Piano (MidiKeyboardState& state) : MidiKeyboardComponent (state, horizontalKeyboard)
    {

        setLowestVisibleKey (36);
        setKeyPressBaseOctave (4);
        setKeyWidth (23);
        setBlackNoteWidthProportion (.62f);
        setColour (keyDownOverlayColourId, Colour (0xff80e7bc));
    }
    void drawWhiteNote (int note, Graphics& g, Rectangle<float> r, bool down, bool over, Colour, Colour) override
    {
        down |= held[note];
        g.setColour (Colour (0xff181718));
        g.fillRect (r);
        auto key = r.reduced (.6f, 0);
        Hardware::shade (g, key, Colour (0xff777470), Colour (0xff9f988d), 2);
        key.removeFromBottom (down ? 1 : 5);
        Hardware::shade (g, key, Colour (0xff898986), Colour (0xfff8f4e9), 2);
        Hardware::shade (g, key.withTrimmedTop (13), Colour (0x00ffffff),
                         down ? Colour (0xff6ae4bb) : over ? Colour (0xffceeee3) : Colour (0x99fffdf5), 2);
        if (note%12 == 0 && r.getX() > 15)
        {
            g.setColour (Colour (0xff585657));
            g.setFont (FontOptions (11, Font::bold));
            g.drawText ("C"+String (note/12-1), key.removeFromBottom (17), Justification::centred);
        }
    }
    void drawBlackNote (int note, Graphics& g, Rectangle<float> r, bool down, bool over, Colour) override
    {
        down |= held[note];
        g.setColour (Colour (0x66000000));
        g.fillRoundedRectangle (r.expanded (1).translated (1,2), 2);
        Hardware::shade (g, r, Colour (0xff18191c), Colour (0xff060608), 2);
        Hardware::shade (g, r.reduced (1, 0).withTrimmedBottom (down ? 2 : 7),
                         Colour (0xff0a0b0d), Colour (down ? 0xff59c5a2 : over ? 0xff616971 : 0xff3a3d40), 2);
    }
};
}
