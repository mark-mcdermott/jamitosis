#include "Tray.h"
#include "Test.h"
using namespace jam;
struct App : JUCEApplication
{
    const String getApplicationName() override { return "Jamitosis"; }
    const String getApplicationVersion() override { return "1.4.0"; }
    bool moreThanOneInstanceAllowed() override
    {
        auto command = getCommandLineParameterArray()[0];
        return command == "--smoke" || command == "--check";
    }
    struct Window : DocumentWindow
    {
        Window (File folder) : DocumentWindow ("Jamitosis", Colour (0xff14171c), allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new Panel (folder), true);
            setResizable (true, false);
            setResizeLimits (700, 500, 1800, 1400);
            auto& prefs = *static_cast<Panel*> (getContentComponent())->s.settings;
            if (! restoreWindowStateFromString (prefs.getStringAttribute ("window")))
                centreWithSize (922, 704);
            if (! prefs.getBoolAttribute ("startHidden")) setVisible (true);
        }
        ~Window() override
        {
            auto& prefs = *static_cast<Panel*> (getContentComponent())->s.settings;
            prefs.setAttribute ("window", getWindowStateAsString());
        }
        std::unique_ptr<Tray> tray;
        void attachTray()
        {
            tray = std::make_unique<Tray> (*this);
            if (tray->s.hidden && ! tray->s.protect) tray->hideRack();
            else if (! isVisible()) tray->showRack();
        }
        void closeButtonPressed() override
        {
            if (tray && tray->getNativeHandle() && tray->s.settings->getBoolAttribute ("keepRunning", true))
                tray->hideRack();
            else JUCEApplication::quit();
        }
    };
    std::unique_ptr<Window> window;
    void initialise (const String&) override
    {
        auto args = getCommandLineParameterArray();
       #if JUCE_MAC
        if (moreThanOneInstanceAllowed()) setDockPresence (false);
       #endif
        if (args[0] == "--check")
        {
            args.remove (0);
            setApplicationReturnValue (check (args));
            quit();
            return;
        }
        if (args[0] == "--smoke")
        {
            auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile (Uuid().toString());
            window = std::make_unique<Window> (temp);
            auto& panel = *static_cast<Panel*> (window->getContentComponent());
            auto& host = panel.s;
            for (int i = 1; i <= 2; ++i)
            {
                OwnedArray<PluginDescription> types;
                host.format.findAllTypesForFile (types, args[i]);
                if (types.isEmpty() || host.rack->insert (host.format, *types[0], i == 1,
                                                         host.rate(), host.block()).isNotEmpty())
                {
                    setApplicationReturnValue (6);
                    quit();
                    return;
                }
                host.rack->slots.back().show();
                if (i == 2)
                {
                    host.rack->slots.front().alias = "Test patch";
                    panel.mixerButton.onClick();
                    auto& strips = panel.mixer->strips;
                    strips[1]->route.setSelectedId (2, sendNotificationSync);
                    strips[1]->mid.setValue (-3, sendNotificationSync);
                    strips[2]->fader.setValue (-6, sendNotificationSync);
                    if (std::abs (host.player.gain.load() - 0.501f) > 0.002f)
                    {
                        setApplicationReturnValue (9);
                        quit();
                        return;
                    }
                }
                panel.name.setText (i == 1 ? "Dry" : "Wet");
                panel.saveFavorite (false);
            }
            auto& face = panel.face;
            face.finishDrag (1, 1);
            bool rackOK = face.rows.size() == 2 && face.rows[1]->dials.isEmpty();
            host.rack->foldReturns = true;
            face.rebuild (face.getWidth(), face.visibleHeight);
            rackOK &= face.rows.size() == 1;
            auto saved = host.rack->snapshot (host.player.gain.load());
            rackOK &= saved->getBoolAttribute ("foldReturns") && saved->getChildElement (1)->getBoolAttribute ("folded");
            host.rack->foldReturns = false;
            face.finishDrag (1, 1);
            face.rows[1]->dials[1]->setValue (4, sendNotificationSync);
            rackOK &= host.rack->slots[1].mix->mid == 4;

            // Use a second instance to verify that a drag carries the effect's own state.
            auto& rack = *host.rack;
            const auto description = rack.slots[1].desc;
            if (rack.insert (host.format, description, false, host.rate(), host.block()).isEmpty())
            {
                rack.slots[2].mix->parallel = true;
                rack.wire();
                panel.refresh();
                const auto original = rack.slots[1].node;
                face.finishDrag (1, 2);
                rackOK &= rack.slots[2].node == original && rack.slots[2].mix->mid == 4
                          && rack.slots[1].mix->mid == 0 && face.rows[2]->mix == rack.slots[2].mix;
            }
            else rackOK = false;
            if (! rackOK)
            {
                setApplicationReturnValue (12);
                quit();
                return;
            }
            panel.startup.setSelectedId (10 + panel.sounds.getSelectedItemIndex(), sendNotificationSync);
            panel.sounds.setSelectedItemIndex (panel.ids.indexOf (
                host.settings->getStringAttribute ("startup")) == 0 ? 1 : 0, sendNotificationSync);
            panel.audio.onClick();
            panel.settingsWindow->closeButtonPressed();
            if (panel.settingsWindow->isVisible()) { setApplicationReturnValue (13); quit(); return; }
            panel.audio.onClick();
            if (! panel.settingsWindow->isVisible()) { setApplicationReturnValue (14); quit(); return; }
            Timer::callAfterDelay (1200, [this, temp]
            {
                auto& dry = static_cast<Panel*> (window->getContentComponent())->s;
                bool ok = dry.rack->slots.size() == 1;
                window.reset();
                window = std::make_unique<Window> (temp);
                auto& wet = static_cast<Panel*> (window->getContentComponent())->s;
                ok = ok && wet.rack->slots.size() == 2 && wet.rack->slots[1].editor != nullptr;
                auto& ui = *static_cast<Panel*> (window->getContentComponent());
                ok = ok && ui.mixer && ui.mixer->strips[0]->title == "Test patch" && ui.mixer->isVisible() && wet.rack->slots[1].mix->parallel
                     && wet.rack->slots[1].mix->mid == -3 && ui.mixer->strips.size() == 3;
                window->attachTray();
                auto* device = wet.devices.getCurrentAudioDevice();
                auto* graph = &wet.rack->graph;
                window->closeButtonPressed();
                ok = ok && ! window->isVisible() && wet.hidden && device && device->isPlaying()
                     && wet.player.getCurrentProcessor() == graph && ! wet.rack->slots[1].editor->isVisible();
                window->tray->showRack();
                ok = ok && window->isVisible() && ! wet.hidden && wet.rack->slots[1].editor->isVisible()
                     && wet.player.getCurrentProcessor() == graph;
                const auto id = wet.settings->getStringAttribute ("startup");
                ui.sounds.setSelectedItemIndex (ui.ids.indexOf (id), sendNotificationSync);
                ok = ok && ui.erase.isEnabled();
                ui.deleteFavorite (id);
                ok = ok && ui.ids.size() == 1 && ! ui.erase.isEnabled() && ui.startup.getSelectedId() == 1
                     && ! wet.favorite (id).exists() && wet.rack->slots.size() == 2;
                wet.settings->setAttribute ("startHidden", true);
                window.reset();
                window = std::make_unique<Window> (temp);
                window->attachTray();
                auto& background = window->tray->s;
                ok = ok && ! window->isVisible() && background.hidden && background.rack->slots.size() == 2
                     && ! background.rack->slots[1].editor && background.rack->slots[1].reopen;
                window->tray->showRack();
                std::cout << "Favorites, tray close, restore and hidden startup: " << (ok ? "PASS" : "FAIL") << std::endl;
                window.reset();
                temp.deleteRecursively();
                setApplicationReturnValue (ok ? 0 : 7);
                quit();
            });
            return;
        }
        window = std::make_unique<Window> (
            File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Jamitosis"));
        window->attachTray();
    }

    void anotherInstanceStarted (const String&) override
    {
        if (window && window->tray) window->tray->showRack();
    }

    void shutdown() override { window.reset(); }
};
START_JUCE_APPLICATION (App)
