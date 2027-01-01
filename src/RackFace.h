#pragma once
#include "Mixer.h"

namespace jam {
struct RackFace : Component
{
    Session& session;
    Hardware& hw;
    std::function<void()> changed;
    struct Row
    {
        int index, y, h;
        bool parallel;
        std::shared_ptr<Mix> mix;
        OwnedArray<Slider> dials;
        std::vector<std::atomic<float>*> values;
        float peaks[2] {};
        bool muted = false;
    };
    OwnedArray<Row> rows;
    int headers[2] {-1,-1}, counts[2] {};
    int drag = -1, target = -1;
    int visibleHeight = 0;
    explicit RackFace (Session& s, Hardware& theme) : session (s), hw (theme) {}

    Colour colour (const Row& row) const { return ! row.index ? hw.mint : row.parallel ? hw.amber : hw.blue; }

    void addDial (Row& row, String label, std::atomic<float>& value, double minimum, double maximum,
                  double reset, String unit)
    {
        auto* k = row.dials.add (new Slider());
        row.values.push_back (&value);
        addAndMakeVisible (k);
        k->setName (label);
        k->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (Slider::TextBoxBelow, false, 82, 16);
        k->setRange (minimum, maximum, minimum == -1 ? .01 : minimum > 0 ? 1 : .1);
        if (minimum > 0) k->setSkewFactorFromMidPoint (1000);
        if (minimum == -80) k->setSkewFactorFromMidPoint (-12);
        k->setDoubleClickReturnValue (true, reset);
        k->setScrollWheelEnabled (false);
        k->setTextValueSuffix (unit);
        k->setColour (Slider::rotarySliderFillColourId, colour (row));
        k->setColour (Slider::textBoxTextColourId, hw.ivory);
        k->setValue (value.load(), dontSendNotification);
        k->onValueChange = [k, &value] { value = (float) k->getValue(); };
    }

    void rebuild (int w, int h)
    {
        rows.clear();
        drag = target = -1;
        visibleHeight = h;
        auto& rack = *session.rack;
        int y = 4;
        auto add = [&] (int i)
        {
            auto& slot = rack.slots[(size_t) i];
            auto* row = rows.add (new Row {i, y, slot.folded ? 46 : 139, slot.mix->parallel, slot.mix});
            y += row->h + 4;
            if (slot.folded) return;
            auto& m = *row->mix;
            addDial (*row, "LOW", m.low, -15,15,0," dB");
            addDial (*row, "MID", m.mid, -15,15,0," dB");
            addDial (*row, "FREQ", m.freq,100,8000,1000," Hz");
            addDial (*row, "HIGH", m.high,-15,15,0," dB");
            if (row->parallel) addDial (*row, "SEND", m.send,-80,0,-12," dB");
            addDial (*row, "PAN", m.pan,-1,1,0,"");
            addDial (*row, i ? "LEVEL" : "DRY", m.db,-80,6,0," dB");
            int n = row->dials.size();
            for (int j = 0; j < n; ++j)
            {
                int x = 54 + (w-177)*j/n;
                row->dials[j]->setBounds (x, row->y+58, (w-177)/n, 75);
            }
        };
        if (! rack.slots.empty()) add (0);
        for (int group : {0,1})
        {
            headers[group] = -1;
            counts[group] = 0;
            for (int i = 1; i < (int) rack.slots.size(); ++i)
                if (rack.slots[(size_t) i].mix->parallel == (group == 1))
                {
                    if (! counts[group]++ && (! group || rack.foldReturns
                        || std::count_if (rack.slots.begin()+1, rack.slots.end(),
                            [] (const Slot& fx) { return fx.mix->parallel; }) > 1))
                    {
                        headers[group] = y;
                        y += 28;
                    }
                    if (! (group ? rack.foldReturns : rack.foldInserts)) add (i);
                }
        }
        setSize (w, jmax (h, y+2));
        repaint();
    }

    void tick()
    {
        auto& slots = session.rack->slots;
        int sends = 0;
        for (auto& slot : slots) sends += slot.mix->parallel ? 1 : 0;
        if (sends != counts[1]) { rebuild (getWidth(), visibleHeight); return; }
        for (auto* row : rows)
        {
            for (int i = 0; i < row->dials.size(); ++i)
            {
                auto* k = row->dials[i];
                if (! k->isMouseButtonDown() && ! k->hasKeyboardFocus (true))
                    k->setValue (row->values[(size_t) i]->load(), dontSendNotification);
            }
            bool dirty = false;
            for (int c = 0; c < 2; ++c)
            {
                float peak = jmax (row->peaks[c]*.62f, row->mix->meter.rackPeak[c].exchange (0));
                if (peak < .001f) peak = 0;
                dirty |= row->peaks[c] != peak;
                row->peaks[c] = peak;
            }
            dirty |= row->muted != row->mix->mute;
            row->muted = row->mix->mute;
            if (dirty) repaint (getWidth()-120, row->y+46, 110, row->h-46);
        }
    }

    static void arrow (Graphics& g, int x, int y, bool folded)
    {
        Path p;
        if (folded) p.addTriangle (x-3,y-5,x+4,y,x-3,y+5);
        else p.addTriangle (x-5,y-3,x+5,y-3,x,y+4);
        g.fillPath (p);
    }

    void button (Graphics& g, String text, int x, int y, int w, Colour tint)
    {
        Rectangle<float> r ((float) x, (float) y, (float) w, 25);
        g.setColour (Colour (0xff080a0e));
        g.fillRoundedRectangle (r.expanded (1), 4);
        Hardware::shade (g, r, Colour (0xff48505a), Colour (0xff24282d), 3);
        g.setColour (tint);
        g.setFont (FontOptions (13, Font::bold));
        g.drawText (text, r, Justification::centred);
    }

    void paint (Graphics& g) override
    {
        int w = getWidth();
        g.fillAll (Colour (0xff0c0e11));
        auto& rack = *session.rack;
        if (rack.slots.empty())
        {
            hw.plate (g, getLocalBounds().reduced (0,4));
            g.setColour (hw.ivory);
            g.setFont (FontOptions (21, Font::bold));
            g.drawText ("Choose an instrument to start playing", 0,getHeight()/2-32,w,32,Justification::centred);
            g.setColour (hw.mint);
            g.setFont (FontOptions (15));
            g.drawText ("Or load a saved sound from Favorites", 0,getHeight()/2+4,w,24,Justification::centred);
            return;
        }
        for (int group : {0,1})
        {
            int y = headers[group];
            if (y < 0) continue;
            g.setColour (group ? hw.amber : hw.blue);
            arrow (g, 61,y+12,group ? rack.foldReturns : rack.foldInserts);
            g.setFont (FontOptions (12, Font::bold));
            g.drawText ((group ? "RETURNS    /    " : "INSERTS    /    ") + String (counts[group]),
                        78,y,w-100,24,Justification::centredLeft);
            g.setColour (Colour (0xff9ba4a9));
            g.drawText (group ? "" : "Serial   /   Drag headers to reorder",
                        w-302,y,285,24,Justification::centredRight);
        }
        for (auto* row : rows)
        {
            int y = row->y, i = row->index;
            if (i >= (int) rack.slots.size()) continue;
            auto& slot = rack.slots[(size_t) i];
            auto accent = colour (*row);
            hw.plate (g, {0,y,w,row->h}, i%3*103);
            g.setColour (accent.withAlpha (.7f));
            g.fillRect (0,y+1,3,row->h-2);
            if (i)
            {
                g.setColour (Colour (0xff9ba3a7));
                for (int a : {0,1}) for (int b : {0,1,2}) g.fillEllipse (76+a*5.f,y+15+b*6.f,2.5f,2.5f);
            }
            g.setColour (hw.ivory);
            arrow (g, 61,y+22,slot.folded);
            g.setColour (accent);
            g.setFont (FontOptions (12, Font::bold));
            g.drawText (i ? "FX " + String (i).paddedLeft ('0',2) : "INST",92,y,50,44,Justification::centredLeft);
            g.setColour (slot.bypass ? Colours::grey : hw.ivory);
            g.setFont (FontOptions (20, Font::bold));
            g.drawText (slot.title(),151,y,w-(i ? 422 : 497),44,Justification::centredLeft);
            button (g,"Editor",w-262,y+9,74,hw.ivory);
            if (i)
            {
                button (g,slot.bypass ? "Bypassed" : "Active",w-180,y+9,82,slot.bypass ? hw.amber : hw.mint);
                button (g,"Remove",w-90,y+9,76,Colour (0xffffb7a9));
            }
            else
            {
                button (g,"Name",w-334,y+9,65,hw.ivory);
                g.setColour (Colour (0xffaeb8b8));
                g.setFont (FontOptions (13));
                g.drawText (slot.title() == slot.desc.name ? slot.desc.manufacturerName : slot.desc.name,w-174,y,156,44,Justification::centredRight);
            }
            if (! slot.folded)
            {
                g.setColour (Colour (0x88000000));
                g.drawHorizontalLine (y+41,54,w-15);
                g.setFont (FontOptions (11.5f, Font::bold));
                g.setColour (hw.ivory);
                for (auto* k : row->dials)
                    g.drawText (k->getName(), k->getX(),y+44,k->getWidth(),15,Justification::centred);
                g.setColour (Colour (0xff080e10));
                g.fillRoundedRectangle (w-116.f,y+64.f,100,47,4);
                for (int c : {0,1})
                    for (int j = 0; j < 18; ++j)
                    {
                        auto led = j > 15 ? Colour (0xffff6048) : j > 12 ? hw.amber : hw.mint;
                        g.setColour (Decibels::gainToDecibels (row->peaks[c]) > -54 + j*3 ? led : led.withAlpha (.12f));
                        g.fillRect (w-110+5*j,y+73+c*16,3,12);
                    }
                g.setColour (accent);
                g.drawText (slot.bypass ? "BYPASS" : row->mix->mute ? "MUTED" : "STEREO",w-116,y+111,100,22,Justification::centred);
            }
            if (target == i && drag != target)
            {
                g.setColour (hw.mint);
                g.fillRect (0, y+(target > drag ? row->h-3 : 0),w,3);
            }
        }
        // Paint cables last so the chassis never covers a connection.
        int previous = -1;
        bool split = false;
        for (auto* row : rows)
        {
            int y = row->y+23;
            Hardware::disc (g, hw.jack, 29,(float) y,22);
            if (previous >= 0)
            {
                auto accent = colour (*row);
                if (rack.slots[(size_t) row->index].bypass) accent = Colour (0xff777675);
                Path lead;
                if (row->parallel)
                {
                    if (split) lead.startNewSubPath (10,previous-12);
                    else
                    {
                        lead.startNewSubPath (29,previous);
                        lead.quadraticTo (10,previous+4,10,previous+20);
                    }
                    lead.lineTo (10,y-12);
                    lead.quadraticTo (10,y,29,y);
                    split = true;
                }
                else
                {
                    lead.startNewSubPath (29,previous);
                    lead.cubicTo (3,previous+16,3,y-16,29,y);
                }
                for (int layer : {0,1,2})
                {
                    g.setColour (layer == 0 ? Colours::black : layer == 1 ? accent.darker (.45f) : accent);
                    g.strokePath (lead, PathStrokeType (layer == 0 ? 7.f : layer == 1 ? 5.f : 2.f,
                                  PathStrokeType::curved, PathStrokeType::rounded));
                }
            }
            previous = y;
        }
        for (auto* row : rows)
        {
            float y = row->y+23.f;
            g.setColour (Colour (0xff080a0d));
            g.fillEllipse (23,y-6,12,12);
            g.setColour (Colour (0xff55585c));
            g.fillEllipse (25,y-5,8,7);
        }
    }

    void renameInstrument (Slot& slot)
    {
        auto* dialog = new AlertWindow ("Instrument name", "Leave blank to use the plug-in name or reported preset.",
                                        MessageBoxIconType::NoIcon, this);
        dialog->addTextEditor ("title", slot.alias, "Display name");
        dialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        SafePointer<RackFace> safe (this);
        dialog->enterModalState (true, ModalCallbackFunction::create ([safe, dialog, mix = slot.mix] (int result)
        {
            if (! safe || result != 1) return;
            auto& slots = safe->session.rack->slots;
            if (slots.empty() || slots.front().mix != mix) return;
            slots.front().alias = dialog->getTextEditorContents ("title").trim().substring (0, 100);
            slots.front().refreshTitle();
            safe->changed();
        }), true);
    }

    void mouseDown (const MouseEvent& e) override
    {
        auto& rack = *session.rack;
        for (int group : {0,1})
            if (headers[group] >= 0 && e.y >= headers[group] && e.y < headers[group]+26)
            {
                auto& fold = group ? rack.foldReturns : rack.foldInserts;
                fold = ! fold;
                rebuild (getWidth(), visibleHeight);
                return;
            }
        for (auto* row : rows)
            if (e.y >= row->y && e.y < row->y+42)
            {
                int i = row->index, x = e.x-getWidth();
                auto& slot = rack.slots[(size_t) i];
                if (! i && x >= -334 && x <= -269) renameInstrument (slot);
                else if (x >= -262 && x <= -188) slot.show();
                else if (i && x >= -180 && x <= -98) { slot.bypass = ! slot.bypass; rack.wire(); repaint(); }
                else if (i && x >= -90 && x <= -14) { rack.remove ((size_t) i); rack.wire(); changed(); }
                else drag = target = i;
                return;
            }
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (drag <= 0) return;
        if (auto* view = findParentComponentOfClass<Viewport>())
        {
            auto pt = e.getEventRelativeTo (view).getPosition();
            view->autoScroll (pt.x,pt.y,24,12);
        }
        for (auto* row : rows)
            if (row->index && e.y >= row->y && e.y < row->y+row->h
                && row->parallel == session.rack->slots[(size_t) drag].mix->parallel)
                target = row->index;
        repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        int from = drag, to = target;
        drag = target = -1;
        if (from >= 0 && (from != to || ! e.mouseWasDraggedSinceMouseDown())) finishDrag (from, to);
    }

    void finishDrag (int from, int to)
    {
        auto& rack = *session.rack;
        if (from != to)
        {
            auto first = rack.slots.begin() + from;
            auto last = rack.slots.begin() + to;
            if (from < to) std::rotate (first, first+1, last+1);
            else std::rotate (last, first, first+1);
            rack.wire();
            changed();
        }
        else
        {
            auto& slot = rack.slots[(size_t) from];
            slot.folded = ! slot.folded;
            rebuild (getWidth(), visibleHeight);
        }
    }
};
}
