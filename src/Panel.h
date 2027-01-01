#pragma once
#include "Mixer.h"

namespace jam {
struct Panel : Component, Timer, ListBoxModel
{
    Session s;
    ComboBox sounds, startup;
    TextEditor name;
    TextButton saveAs {"Save new"}, update {"Update"}, erase {"Delete"}, instrument {"Choose instrument"},
               effect {"+ Effect"}, audio {"Audio & MIDI"}, panic {"Panic"}, retry {"Reload session"};
    Label status, level, startLabel, signal;
    Slider gain;
    TextButton mixerButton {"Mixer"};
    std::unique_ptr<Mixer> mixer;
    ListBox list {"Rack", this};
    StringArray ids;
    std::unique_ptr<DialogWindow> settingsWindow;
    int ticks = 0;
    bool midiActive = false;
    const Colour mint {0xff80e7bc}, ink {0xff14171c}, slate {0xff262c35};

    explicit Panel (File folder) : s (folder)
    {
        setSize (740, 540);
        for (Component* c : std::initializer_list<Component*> {&sounds, &startup, &name, &saveAs,
             &update, &erase, &instrument, &effect, &audio, &panic, &retry, &status, &level, &startLabel,
             &signal, &gain, &list}) addAndMakeVisible (c);
        addAndMakeVisible (mixerButton);
        mixerButton.onClick = [this]
        {
            s.settings->setAttribute ("mixer", ! (mixer && mixer->isVisible()));
            updateMixer();
        };
        list.setColour (ListBox::backgroundColourId, ink);
        list.setRowHeight (60);
        signal.setText ("MIDI", dontSendNotification);
        sounds.setTextWhenNothingSelected ("Favorites");
        name.setTextToShowWhenEmpty ("Name this sound", Colours::grey);
        level.setText ("Master", dontSendNotification);
        startLabel.setText ("On launch", dontSendNotification);
        gain.setSliderStyle (Slider::LinearHorizontal);
        gain.setTextBoxStyle (Slider::TextBoxRight, false, 54, 26);
        gain.setRange (0, 100, 0.1);
        gain.setColour (Slider::trackColourId, mint);
        gain.setTextValueSuffix ("%");
        gain.onValueChange = [this] { s.player.gain = (float) gain.getValue() / 100; };
        refreshFavorites();
        sounds.onChange = [this]
        {
            if (sounds.getSelectedId() == 0) return;
            s.warning.clear();
            s.load (s.favorite (ids[sounds.getSelectedItemIndex()]));
            if (s.warning.isEmpty()) name.setText (sounds.getText());
            else sounds.setSelectedId (0, dontSendNotification);
            refresh();
        };
        saveAs.onClick = [this] { saveFavorite (false); };
        update.onClick = [this] { saveFavorite (true); };
        erase.setColour (TextButton::textColourOffId, Colour (0xffffaaa5));
        erase.onClick = [this]
        {
            const auto id = ids[sounds.getSelectedItemIndex()];
            if (id.isEmpty()) return;
            String prompt = "Delete \"" + sounds.getText() + "\" from Favorites? The current rack will stay open.";
            if (isStartup (id)) prompt += " Startup will switch to Resume last session.";
            SafePointer<Panel> safe (this);
            AlertWindow::showOkCancelBox (MessageBoxIconType::WarningIcon, "Delete favorite?",
                prompt, "Delete", "Cancel", this,
                ModalCallbackFunction::create ([safe, id] (int result)
                {
                    if (safe && result == 1) safe->deleteFavorite (id);
                }));
        };
        instrument.onClick = [this] { browse (true); };
        effect.onClick = [this] { browse (false); };
        panic.onClick = [this] { s.player.panic(); };
        retry.onClick = [this]
        {
            s.warning.clear();
            s.load (s.working);
            sounds.setSelectedId (0, dontSendNotification);
            name.clear();
            refresh();
        };
        audio.onClick = [this]
        {
            if (! settingsWindow)
            {
                settingsWindow = std::make_unique<DialogWindow> ("Audio & MIDI", slate, true);
                auto* chooser = new AudioDeviceSelectorComponent (s.devices, 0, 0, 2, 2, true, false, true, false);
                chooser->setSize (480, 440);
                settingsWindow->setUsingNativeTitleBar (true);
                settingsWindow->setContentOwned (chooser, true);
                settingsWindow->centreAroundComponent (this, 480, 440);
            }
            settingsWindow->setVisible (true);
            settingsWindow->toFront (true);
        };
        startup.onChange = [this]
        {
            const int id = startup.getSelectedId();
            if (id >= 10) s.settings->setAttribute ("startup", ids[id - 10]);
            s.settings->setAttribute ("mode", id >= 10 ? 2 : id);
            message ("Startup saved: " + startup.getText());
            s.save();
        };
        refresh();
        startTimer (125);
    }

    ~Panel() override { stopTimer(); list.setModel (nullptr); }

    void message (String text) { status.setText (text, dontSendNotification); }

    void refreshFavorites (String select = {})
    {
        startup.clear (dontSendNotification);
        startup.addItem ("Resume last session", 1);
        startup.addItem ("Empty rack", 3);
        ids.clear();
        sounds.clear (dontSendNotification);
        for (auto file : s.dir.findChildFiles (File::findFiles, false, "sound-*.xml"))
            if (auto xml = parseXML (file))
            {
                auto id = file.getFileNameWithoutExtension().substring (6);
                ids.add (id);
                sounds.addItem (xml->getStringAttribute ("name"), ids.size());
                startup.addItem (xml->getStringAttribute ("name"), 9 + ids.size());
                if (select == id) sounds.setSelectedId (ids.size(), dontSendNotification);
            }
        int mode = s.settings->getIntAttribute ("mode", 1);
        int index = ids.indexOf (s.settings->getStringAttribute ("startup"));
        startup.setSelectedId (mode == 2 ? (index < 0 ? 0 : 10 + index) : mode, dontSendNotification);
    }

    bool isStartup (const String& id) const
    {
        return s.settings->getIntAttribute ("mode") == 2
            && s.settings->getStringAttribute ("startup") == id;
    }

    void deleteFavorite (const String& id)
    {
        if (id.isEmpty() || ! ids.contains (id)) return;
        auto file = s.favorite (id);
        auto archive = s.dir.getChildFile ("Deleted");
        if (archive.createDirectory().failed() || ! file.moveFileTo (archive.getNonexistentChildFile (
                file.getFileNameWithoutExtension(), ".xml")))
        {
            message ("Could not delete favorite");
            return;
        }
        const bool resetStartup = isStartup (id);
        if (resetStartup) s.settings->setAttribute ("mode", 1);
        if (s.settings->getStringAttribute ("startup") == id)
            s.settings->removeAttribute ("startup");
        auto selected = ids[sounds.getSelectedItemIndex()];
        refreshFavorites (selected == id ? String() : selected);
        if (resetStartup) s.save();
        const bool failed = s.warning.isNotEmpty();
        refresh();
        if (! failed) message (resetStartup ? "Deleted favorite. Startup will resume the last session."
                                           : "Deleted favorite");
    }

    void saveFavorite (bool replace)
    {
        auto title = name.getText().trim();
        if (title.isEmpty()) { message ("Enter a name for this favorite"); return; }
        auto id = replace ? ids[sounds.getSelectedItemIndex()] : Uuid().toString();
        if (id.isEmpty()) return;
        auto xml = s.rack->snapshot (s.player.gain.load());
        xml->setAttribute ("name", title);
        if (s.write (s.favorite (id), *xml))
        {
            refreshFavorites (id);
            refresh();
            message ("Saved " + title);
        }
    }

    void updateMixer()
    {
        if (s.hidden || ! s.settings->getBoolAttribute ("mixer"))
        {
            mixer.reset();
            return;
        }
        if (! mixer) mixer = std::make_unique<Mixer> (s, gain);
        else mixer->rebuild();
        mixer->setVisible (true);
        mixer->toFront (false);
    }

    void refresh()
    {
        resized();
        updateMixer();
        list.updateContent();
        list.repaint();
        gain.setValue (s.player.gain.load() * 100, dontSendNotification);
        effect.setEnabled (getNumRows() > 0);
        saveAs.setEnabled (getNumRows() > 0);
        erase.setEnabled (sounds.getSelectedId() > 0);
        update.setEnabled (getNumRows() > 0 && sounds.getSelectedId() > 0);
        retry.setVisible (s.protect);
        message (s.warning.isNotEmpty() ? s.warning : s.devices.getCurrentAudioDevice()
                 ? s.devices.getCurrentAudioDevice()->getName() : "No audio output. Open Audio & MIDI.");
        s.warning.clear();
        repaint();
    }

    void browse (bool synth)
    {
        auto paths = s.format.searchPathsForPlugins (s.format.getDefaultLocationsToSearch(), true, false);
        paths.sortNatural();
        PopupMenu menu;
        for (int i = 0; i < paths.size(); ++i)
            menu.addItem (i + 1, File (paths[i]).getFileNameWithoutExtension());
        if (paths.isEmpty()) { message ("No VST3 files found in standard folders"); return; }
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (synth ? &instrument : &effect),
            [this, safe = SafePointer<Panel> (this), paths, synth] (int id)
            {
                if (! safe || ! id) return;
                s.loading.create();
                OwnedArray<PluginDescription> types;
                s.format.findAllTypesForFile (types, paths[id - 1]);
                auto* type = types.isEmpty() ? nullptr : types[0];
                for (auto* t : types)
                    if (t->isInstrument == synth) { type = t; break; }
                s.warning = type ? s.rack->insert (s.format, *type, synth, s.rate(), s.block())
                                 : "Cannot load this VST3";
                if (s.warning.isEmpty())
                {
                    s.protect = false;
                    if (synth)
                    {
                        sounds.setSelectedId (0, dontSendNotification);
                        name.setText (type->name);
                    }
                    s.rack->slots[synth ? 0 : getNumRows() - 1].show();
                }
                s.loading.deleteFile();
                refresh();
            });
    }

    int getNumRows() override { return (int) s.rack->slots.size(); }

    void paintListBoxItem (int i, Graphics& g, int w, int h, bool) override
    {
        if (i >= getNumRows()) return;
        auto& slot = s.rack->slots[(size_t) i];
        g.setColour (slate);
        g.fillRoundedRectangle (0, 2, (float) w, (float) h - 4, 8);
        g.setColour (mint);
        g.drawText (i ? "FX " + String (i) : "INST", 14, 0, 48, h, Justification::centredLeft);
        g.setColour (Colours::white);
        g.setFont (FontOptions (17));
        g.drawText (slot.desc.name, 72, 0, w - 420, h, Justification::centredLeft);
        StringArray buttons {"Editor", slot.bypass ? "Bypassed" : "Active", "Up", "Down", "Remove"};
        g.setFont (FontOptions (14));
        for (int b = 0; b < (i ? 5 : 1); ++b)
        {
            g.setColour (b == 1 && ! slot.bypass ? mint : Colours::whitesmoke);
            g.drawText (buttons[b], w - 340 + 68*b, 0, 68, h, Justification::centred);
        }
    }

    void listBoxItemClicked (int i, const MouseEvent& e) override
    {
        auto& slots = s.rack->slots;
        auto& item = slots[(size_t) i];
        int x = e.x - list.getRowPosition (i, true).getWidth() + 340;
        if (x < 68) { item.show(); return; }
        if (! i) return;
        switch (x / 68)
        {
            case 1: item.bypass = ! item.bypass; break;
            case 2: if (i > 1) std::swap (item, slots[(size_t) i - 1]); break;
            case 3: if (i + 1 < getNumRows()) std::swap (item, slots[(size_t) i + 1]); break;
            case 4: s.rack->remove ((size_t) i); break;
        }
        s.rack->wire();
        refresh();
    }

    void timerCallback() override
    {
        const bool active = s.player.activity.exchange (false);
        if (active != midiActive)
        {
            midiActive = active;
            repaint (signal.getBounds().expanded (12, 0));
        }
        if (++ticks % 8 == 0)
        {
            s.checkOutput();
            if (s.player.muted.load() || ! s.devices.getCurrentAudioDevice())
                message ("Output unavailable or muted. Check Audio & MIDI.");
            else if (status.getText().startsWith ("Output unavailable"))
                message (s.devices.getCurrentAudioDevice()->getName());
        }
        if (ticks % 120 == 0) s.save();
        if (s.warning.isNotEmpty()) { message (s.warning); s.warning.clear(); }
    }

    void paint (Graphics& g) override
    {
        g.fillAll (ink);
        g.setColour (midiActive ? mint : Colour (0xff515963));
        g.fillEllipse ((float) signal.getRight(), (float) signal.getBounds().getCentreY() - 3.5f, 7.0f, 7.0f);
        g.setColour (mint);
        g.setFont (FontOptions (27, Font::bold));
        g.drawText ("jamitosis", 24, 12, 200, 40, Justification::centredLeft);
        if (! getNumRows())
        {
            g.setColour (Colours::lightgrey);
            g.setFont (FontOptions (16));
            g.drawText ("Choose an instrument or load a favorite to play.", 24, 166, 600, 36, Justification::centredLeft);
        }
    }

    void resized() override
    {
        int w = getWidth(), h = getHeight();
        signal.setBounds (w-290, 16, 46, 32);
        audio.setBounds (w-226, 16, 120, 32);
        panic.setBounds (w-98, 16, 74, 32);
        sounds.setBounds (24, 68, 210, 34);
        name.setBounds (242, 68, w-534, 34);
        saveAs.setBounds (w-284, 68, 92, 34);
        erase.setBounds (w-98, 68, 74, 34);
        update.setBounds (w-184, 68, 78, 34);
        instrument.setBounds (24, 122, 164, 32);
        effect.setBounds (196, 122, 98, 32);
        mixerButton.setBounds (302, 122, 90, 32);
        retry.setBounds (w-170, 122, 146, 32);
        list.setBounds (24, getNumRows() ? 168 : 210, w-48, h-318);
        startLabel.setBounds (20, h-91, 82, 32);
        startup.setBounds (104, h-91, 182, 32);
        level.setBounds (w-326, h-91, 62, 32);
        gain.setBounds (w-260, h-91, 236, 32);
        status.setBounds (20, h-48, w-40, 32);
    }
};
}
