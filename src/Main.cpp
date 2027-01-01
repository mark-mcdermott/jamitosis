#include "Panel.h"
#include "Test.h"
using namespace jam;
struct App : JUCEApplication
{
    const String getApplicationName() override { return "Jamitosis"; }
    const String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override { return getCommandLineParameterArray()[0] == "--smoke"; }
    struct Window : DocumentWindow
    {
        Window (File folder) : DocumentWindow ("Jamitosis", Colour (0xff14171c), allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new Panel (folder), true);
            setResizable (true, false);
            setResizeLimits (700, 460, 1800, 1400);
            auto& prefs = *static_cast<Panel*> (getContentComponent())->s.settings;
            if (! restoreWindowStateFromString (prefs.getStringAttribute ("window")))
                centreWithSize (740, 540);
            setVisible (true);
        }
        ~Window() override
        {
            auto& prefs = *static_cast<Panel*> (getContentComponent())->s.settings;
            prefs.setAttribute ("window", getWindowStateAsString());
        }
        void closeButtonPressed() override { JUCEApplication::quit(); }
    };
    std::unique_ptr<Window> window;
    void initialise (const String&) override
    {
        auto args = getCommandLineParameterArray();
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
                panel.name.setText (i == 1 ? "Dry" : "Wet");
                panel.saveFavorite (false);
            }
            panel.startup.setSelectedId (10 + panel.sounds.getSelectedItemIndex(), sendNotificationSync);
            panel.sounds.setSelectedItemIndex (panel.ids.indexOf (
                host.settings->getStringAttribute ("startup")) == 0 ? 1 : 0, sendNotificationSync);
            panel.audio.onClick();
            Timer::callAfterDelay (1200, [this, temp]
            {
                auto& dry = static_cast<Panel*> (window->getContentComponent())->s;
                bool ok = dry.rack->slots.size() == 1;
                window.reset();
                window = std::make_unique<Window> (temp);
                auto& wet = static_cast<Panel*> (window->getContentComponent())->s;
                ok = ok && wet.rack->slots.size() == 2 && wet.rack->slots[1].editor != nullptr;
                auto& ui = *static_cast<Panel*> (window->getContentComponent());
                const auto id = wet.settings->getStringAttribute ("startup");
                ui.sounds.setSelectedItemIndex (ui.ids.indexOf (id), sendNotificationSync);
                ok = ok && ui.erase.isEnabled();
                ui.deleteFavorite (id);
                ok = ok && ui.ids.size() == 1 && ! ui.erase.isEnabled() && ui.startup.getSelectedId() == 1
                     && ! wet.favorite (id).exists() && wet.rack->slots.size() == 2;
                std::cout << "Dry, fixed wet startup and favorite deletion: " << (ok ? "PASS" : "FAIL") << std::endl;
                window.reset();
                temp.deleteRecursively();
                setApplicationReturnValue (ok ? 0 : 7);
                quit();
            });
            return;
        }
        window = std::make_unique<Window> (
            File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Jamitosis"));
    }

    void shutdown() override { window.reset(); }
};
START_JUCE_APPLICATION (App)
