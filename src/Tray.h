#pragma once
#include "Panel.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace jam {
#if JUCE_MAC
void setDockPresence (bool);
bool loginEnabled();
String setLogin (bool);
#elif JUCE_WINDOWS
inline const String runKey = R"(HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run\Jamitosis)";
inline bool loginEnabled() { return WindowsRegistry::getValue (runKey).isNotEmpty(); }
inline String setLogin (bool enabled)
{
    auto path = File::getSpecialLocation (File::currentExecutableFile).getFullPathName().quoted();
    bool ok = enabled ? WindowsRegistry::setValue (runKey, path) : WindowsRegistry::deleteValue (runKey);
    return ok ? String() : "Could not update the Windows startup entry.";
}
#endif

struct Tray final : SystemTrayIconComponent
{
   #if JUCE_MAC
    // JUCE dispatches native status-item actions through its current main menu model.
    struct MainMenu : MenuBarModel
    {
        StringArray getMenuBarNames() override { return {}; }
        PopupMenu getMenuForIndex (int, const String&) override { return {}; }
        void menuItemSelected (int, int) override {}
    } model;

    ~Tray() override { MenuBarModel::setMacMainMenu (nullptr); }
   #endif

    DocumentWindow& window;
    Panel& panel;
    Session& s;

    explicit Tray (DocumentWindow& w)
        : window (w), panel (*static_cast<Panel*> (w.getContentComponent())), s (panel.s)
    {
       #if JUCE_MAC
        MenuBarModel::setMacMainMenu (&model);
       #endif
        Image icon (Image::ARGB, 36, 36, true);
        Graphics g (icon);
        g.setColour (panel.mint);
        const int heights[] { 10, 22, 32, 16, 24 };
        for (int i = 0; i < 5; ++i)
            g.fillRoundedRectangle (2.0f + i * 7, 18.0f - heights[i] / 2, 4, (float) heights[i], 2);
        setIconImage (icon, icon);
        setIconTooltip ("Jamitosis");
    }

    void showRack()
    {
        s.hidden = false;
       #if JUCE_MAC
        if (! JUCEApplication::getInstance()->moreThanOneInstanceAllowed()) setDockPresence (true);
       #endif
        Process::makeForegroundProcess();
        window.setVisible (true);
        window.setMinimised (false);
        window.toFront (true);
        panel.updateMixer();
        for (auto& slot : s.rack->slots)
            if (slot.reopen) slot.show();
    }

    void hideRack()
    {
        if (! getNativeHandle()) { showRack(); return; }
        s.hidden = true;
        panel.updateMixer();
        if (panel.settingsWindow) panel.settingsWindow->setVisible (false);
        for (auto& slot : s.rack->slots) slot.hideEditor();
        window.setVisible (false);
       #if JUCE_MAC
        setDockPresence (false);
       #endif
    }

    void mouseDown (const MouseEvent& event) override
    {
       #if JUCE_WINDOWS
        if (! event.mods.isPopupMenu()) { showRack(); return; }
       #else
        ignoreUnused (event);
       #endif
        PopupMenu menu, favorites, volume;
        menu.addItem (s.hidden || window.isMinimised() ? "Show Jamitosis" : "Hide Jamitosis", [this]
        {
            if (s.hidden || window.isMinimised()) showRack();
            else hideRack();
        });
        for (int i = 0; i < panel.ids.size(); ++i)
            favorites.addItem (panel.sounds.getItemText (i), true, panel.sounds.getSelectedItemIndex() == i,
                [this, id = panel.ids[i]]
                {
                    int index = panel.ids.indexOf (id);
                    if (index < 0) return;
                    panel.sounds.setSelectedItemIndex (index, dontSendNotification);
                    panel.sounds.onChange();
                    if (! panel.sounds.getSelectedId()) showRack();
                });
        menu.addSubMenu ("Favorites", favorites, ! panel.ids.isEmpty());
        for (int i = 100; i >= 0; i -= 10)
            volume.addItem (String (i) + "%", true, panel.gain.getValue() == i,
                            [this, i] { panel.gain.setValue (i, sendNotificationSync); });
        menu.addSubMenu ("Master volume (" + String (roundToInt (panel.gain.getValue())) + "%)", volume);
        menu.addItem ("Mixer", true, panel.mixer && panel.mixer->isVisible(), [this]
        {
            if (s.hidden) { s.settings->setAttribute ("mixer", true); showRack(); }
            else panel.mixerButton.onClick();
        });
        menu.addItem ("Audio & MIDI...", [this] { showRack(); panel.audio.onClick(); });
        menu.addItem ("Panic", [this] { s.player.panic(); });
        menu.addSeparator();
        auto option = [&] (String title, String key, bool fallback)
        {
            bool on = s.settings->getBoolAttribute (key, fallback);
            menu.addItem (title, true, on, [this, key, on]
            {
                s.settings->setAttribute (key, ! on);
                s.write (s.prefs, *s.settings);
            });
        };
        option ("Keep running when window closes", "keepRunning", true);
        option ("Start hidden", "startHidden", false);
        const bool login = loginEnabled();
        menu.addItem ("Launch at login", true, login, [this, login]
        {
            auto error = setLogin (! login);
            if (error.isNotEmpty())
            {
                showRack();
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Launch at login", error);
            }
        });
        menu.addSeparator();
        menu.addItem ("Quit Jamitosis", [] { JUCEApplication::quit(); });
       #if JUCE_MAC
        showDropdownMenu (menu);
       #else
        menu.showMenuAsync (PopupMenu::Options().withDeletionCheck (*this));
       #endif
    }
};
}
