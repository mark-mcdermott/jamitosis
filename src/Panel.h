#pragma once
#include "RackFace.h"

namespace jam {
struct AudioSettings final : DialogWindow
{
    AudioSettings() : DialogWindow ("Audio & MIDI", Colour (0xff262c35), true) {}
    void closeButtonPressed() override { setVisible (false); }
    bool keyPressed (const KeyPress& key) override
    {
        if (key == KeyPress ('w', ModifierKeys::commandModifier, 0))
        {
            closeButtonPressed();
            return true;
        }
        return DialogWindow::keyPressed (key);
    }
};

struct Panel : Component, Timer, MidiKeyboardState::Listener
{
    Session s;
    Hardware hw;
    RackFace face {s, hw};
    Viewport view;
    MidiKeyboardState keys;
    Piano piano {keys};
    TextButton keysButton {"Keys"};
    ComboBox sounds, startup;
    TextEditor name;
    TextButton saveAs {"Save new"}, update {"Update"}, erase {"Delete"}, instrument {"Choose instrument"},
               effect {"+ Effect"}, audio {"Audio & MIDI"}, panic {"Panic"}, retry {"Reload session"};
    Label status, level, startLabel, signal;
    Slider gain;
    TextButton mixerButton {"Mixer"};
    std::unique_ptr<Mixer> mixer;

    StringArray ids;
    std::unique_ptr<DialogWindow> settingsWindow;
    int ticks = 0;
    bool midiActive = false;
    const Colour mint {0xff80e7bc}, ink {0xff14171c};

    explicit Panel (File folder) : s (folder)
    {
        setLookAndFeel (&hw);
        keys.addListener (this);
        view.setViewedComponent (&face, false);
        view.setScrollBarsShown (true, false);
        view.setScrollBarThickness (10);
        view.setScrollOnDragMode (Viewport::ScrollOnDragMode::never);
        face.changed = [this] { refresh(); };
        keysButton.setClickingTogglesState (true);
        keysButton.setToggleState (s.settings->getBoolAttribute ("keys", true), dontSendNotification);
        keysButton.onClick = [this]
        {
            keys.allNotesOff (0);
            s.settings->setAttribute ("keys", keysButton.getToggleState());
            resized();
            repaint();
        };
        saveAs.setColour (TextButton::buttonColourId, hw.mint);
        saveAs.setColour (TextButton::textColourOffId, ink);
        panic.setColour (TextButton::textColourOffId, Colour (0xffffa891));
        setSize (922, 704);
        for (Component* c : std::initializer_list<Component*> {&sounds, &startup, &name, &saveAs,
             &update, &erase, &instrument, &effect, &audio, &panic, &retry, &status, &level, &startLabel,
             &signal, &gain, &view, &keysButton, &piano}) addAndMakeVisible (c);
        addAndMakeVisible (mixerButton);
        mixerButton.onClick = [this]
        {
            s.settings->setAttribute ("mixer", ! (mixer && mixer->isVisible()));
            updateMixer();
        };
        piano.setVisible (keysButton.getToggleState());
        signal.setText ("MIDI", dontSendNotification);
        sounds.setTextWhenNothingSelected ("Favorites");
        name.setJustification (Justification::centredLeft);
        name.setIndents (8, 0);
        name.setFont (FontOptions (15));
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
                settingsWindow = std::make_unique<AudioSettings>();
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

    ~Panel() override
    {
        stopTimer();
        keys.allNotesOff (0);
        keys.removeListener (this);
        view.setViewedComponent (nullptr);
        setLookAndFeel (nullptr);
    }

    void sendKey (MidiMessage m)
    {
        m.setTimeStamp (Time::getMillisecondCounterHiRes()/1000.0);
        s.player.handleIncomingMidiMessage (nullptr, m);
    }
    void handleNoteOn (MidiKeyboardState*, int c, int n, float v) override { sendKey (MidiMessage::noteOn (c,n,v)); }
    void handleNoteOff (MidiKeyboardState*, int c, int n, float) override { sendKey (MidiMessage::noteOff (c,n)); }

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
        instrument.setButtonText (getNumRows() ? "Change instrument" : "Choose instrument");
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

    int getNumRows() const { return (int) s.rack->slots.size(); }

    void timerCallback() override
    {
        if (isShowing()) face.tick();
        piano.sync (s.player);
        mixerButton.setToggleState (mixer && mixer->isVisible(), dontSendNotification);
        const bool active = s.player.activity.exchange (false);
        if (active != midiActive)
        {
            midiActive = active;
            repaint (signal.getBounds().expanded (12, 0));
        }
        if (++ticks % 8 == 0)
        {
            if (isShowing() && ! s.rack->slots.empty())
            {
                auto& instrumentSlot = s.rack->slots.front();
                if (instrumentSlot.refreshTitle())
                {
                    face.repaint();
                    if (mixer) mixer->refreshTitle();
                }
            }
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
        int w = getWidth(), h = getHeight();
        g.fillAll (Colour (0xff090c0e));
        hw.plate (g, {0,0,w,60});
        hw.plate (g, {0,61,w,58}, 272);
        hw.plate (g, {0,h-79,w,79}, 130);
        for (int x : {0, w-21})
        {
            g.drawImage (hw.wood,x,119,21,h-198,x ? 220 : 34,0,38,600);
            for (int i : {0,1,18,19,20})
            {
                g.setColour (i == 1 ? Colour (0x60ffdfb0) : Colour (0x78000000));
                g.fillRect (x+i,119,1,h-198);
            }
            for (int y : {132,h-92})
            {
                g.setColour (Colour (0xff151516));
                g.fillEllipse (x+6.f,y-4.f,9,9);
                g.setColour (Colour (0xff858284));
                g.drawLine (x+8.f,y+3.f,x+13.f,y-2.f,1.3f);
            }
        }
        g.setColour (midiActive ? mint : Colour (0xff50585d));
        g.fillEllipse (signal.getRight()+1.f,27.f,7,7);
        g.setColour (hw.mint);
        for (int i = 0; i < 5; ++i)
        {
            const int heights[] {10,20,31,14,22};
            g.fillRoundedRectangle (21.f+i*6,30.f-heights[i]*.5f,3.6f,heights[i],1.8f);
        }
        g.setFont (FontOptions (29, Font::bold));
        g.drawText ("jamitosis", 59,6,175,44,Justification::centredLeft);
        g.setColour (hw.ivory);
        g.setFont (FontOptions (12, Font::bold));
        g.drawText ("DEVICE RACK",38,120,99,45,Justification::centredLeft);
        if (keysButton.getToggleState())
        {
            g.setColour (Colour (0xff75212b));
            g.fillRect (22, piano.getY()-4, w-44, 4);
        }
    }

    void resized() override
    {
        int w = getWidth(), h = getHeight();
        signal.setBounds (w-430,14,44,32);
        keysButton.setBounds (w-362,14,61,32);
        mixerButton.setBounds (w-294,14,71,32);
        audio.setBounds (w-216,14,117,32);
        panic.setBounds (w-92,14,71,32);
        int pick = (w-306)/2;
        sounds.setBounds (21,72,pick,35);
        name.setBounds (29+pick,72,w-300-pick,35);
        saveAs.setBounds (w-263,72,84,35);
        update.setBounds (w-172,72,74,35);
        erase.setBounds (w-91,72,70,35);
        instrument.setBounds (w-307,127,157,30);
        effect.setBounds (w-143,127,106,30);
        retry.setBounds (146,127,142,30);
        bool show = keysButton.getToggleState();
        piano.setVisible (show);
        int keyHeight = show ? jlimit (60,103,h/7) : 0;
        piano.setBounds (22,h-81-keyHeight,w-44,keyHeight);
        view.setBounds (22,165,w-44,h-252-keyHeight);
        face.rebuild (view.getWidth()-10, view.getHeight());
        startLabel.setBounds (17,h-71,80,32);
        startup.setBounds (99,h-71,w/3,32);
        level.setBounds (w/2+15,h-71,65,32);
        gain.setBounds (w/2+80,h-71,w-w/2-99,32);
        status.setBounds (17,h-37,w-34,30);
    }
};
}
