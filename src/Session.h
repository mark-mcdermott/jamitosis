#pragma once
#include "Rack.h"

namespace jam {
inline String restore (Rack& next, VST3PluginFormat& format, const XmlElement& xml,
                       double rate, int block)
{
    const auto version = xml.getIntAttribute ("version");
    if (! xml.hasTagName ("rack") || (version != 1 && version != 2))
        return "Unsupported session";
    next.master->load (xml);
    next.foldInserts = xml.getBoolAttribute ("foldInserts");
    next.foldReturns = xml.getBoolAttribute ("foldReturns");
    for (auto* item : xml.getChildIterator())
    {
        PluginDescription desc;
        if (! item->getFirstChildElement() || ! desc.loadFromXml (*item->getFirstChildElement()))
            return "Invalid device description";
        if (! File::isAbsolutePath (desc.fileOrIdentifier)
            || ! File (desc.fileOrIdentifier).exists())
        {
            const auto filename = desc.fileOrIdentifier.replaceCharacter ((juce_wchar) 92, '/')
                                      .fromLastOccurrenceOf ("/", false, false);
            bool found = false;
            for (auto path : format.searchPathsForPlugins (format.getDefaultLocationsToSearch(), true, false))
            {
                if (! File (path).getFileName().equalsIgnoreCase (filename)) continue;
                OwnedArray<PluginDescription> types;
                format.findAllTypesForFile (types, path);
                for (auto* t : types)
                    if (t->uniqueId == desc.uniqueId && t->manufacturerName == desc.manufacturerName)
                    {
                        desc = *t;
                        found = true;
                        break;
                    }
                if (found) break;
            }
            if (! found) return "Missing plug-in: " + desc.name;
        }
        auto error = next.insert (format, desc, next.slots.empty(), rate, block, item);
        if (error.isNotEmpty()) return error;
    }
    return {};
}

struct Session
{
    File dir;
    File prefs = dir.getChildFile ("preferences.xml"), working = dir.getChildFile ("session.xml");
    File loading = dir.getChildFile ("loading");
    Xml settings = parseXML (prefs);
    VST3PluginFormat format;
    AudioDeviceManager devices;
    Player player;
    std::unique_ptr<Rack> rack = std::make_unique<Rack>();
    String warning;
    bool protect = false, hidden = false;

    explicit Session (File folder) : dir (folder)
    {
        dir.createDirectory();
        if (! settings) settings = std::make_unique<XmlElement> ("preferences");
        auto* saved = settings->getChildByName ("DEVICESETUP");
        if (saved) player.preferred = saved->getStringAttribute ("audioOutputDeviceName");
        warning = devices.initialise (0, 2, saved, saved == nullptr);
        devices.addAudioCallback (&player);
        devices.addMidiInputDeviceCallback ({}, &player);
        player.setProcessor (&rack->graph);
        if (loading.existsAsFile())
        {
            protect = true;
            warning = "Load interrupted. Choose a sound or retry the last session.";
            loading.deleteFile();
            return;
        }
        hidden = settings->getBoolAttribute ("startHidden");
        auto mode = settings->getIntAttribute ("mode", 1);
        if (mode == 1 && working.existsAsFile()) load (working);
        if (mode == 2) load (favorite (settings->getStringAttribute ("startup")));
    }

    ~Session()
    {
        save();
        devices.removeMidiInputDeviceCallback ({}, &player);
        devices.removeAudioCallback (&player);
        player.setProcessor (nullptr);
    }

    double rate() { auto* d = devices.getCurrentAudioDevice(); return d ? d->getCurrentSampleRate() : 44100; }
    int block() { auto* d = devices.getCurrentAudioDevice(); return d ? d->getCurrentBufferSizeSamples() : 512; }
    File favorite (String id) const { return dir.getChildFile ("sound-" + id + ".xml"); }

    bool write (const File& file, const XmlElement& data)
    {
        if (data.writeTo (file)) return true;
        warning = "Could not save " + file.getFileName();
        return false;
    }

    void checkOutput()
    {
        auto* device = devices.getCurrentAudioDevice();
        if (device && ! player.muted.load()) return;
        // A deliberate selection in the device chooser changes the explicit setup.
        if (auto state = devices.createStateXml())
            if (device && state->getStringAttribute ("audioOutputDeviceName") == device->getName())
            {
                player.preferred = device->getName();
                player.muted = false;
                return;
            }
        auto* setup = settings->getChildByName ("DEVICESETUP");
        if (! setup || player.preferred.isEmpty()) return;
        for (auto* type : devices.getAvailableDeviceTypes())
            if (type->getTypeName() == setup->getStringAttribute ("deviceType")
                && type->getDeviceNames().contains (player.preferred))
            {
                devices.initialise (0, 2, setup, false);
                return;
            }
    }

    void save()
    {
        if (! protect) write (working, *rack->snapshot (player.gain.load()));
        auto state = devices.createStateXml();
        if (state && ! player.muted.load() && devices.getCurrentAudioDevice())
        {
            settings->deleteAllChildElementsWithTagName ("DEVICESETUP");
            settings->addChildElement (state.release());
        }
        write (prefs, *settings);
    }

    void load (const File& file)
    {
        auto xml = parseXML (file);
        if (! xml) { warning = "Sound unavailable"; protect = true; return; }
        loading.create();
        auto next = std::make_unique<Rack>();
        auto error = restore (*next, format, *xml, rate(), block());
        if (error.isEmpty())
        {
            player.setProcessor (nullptr);
            player.gain = jlimit (0.0f, 1.0f, (float) xml->getDoubleAttribute ("gain", 0.5));
            rack = std::move (next);
            player.setProcessor (&rack->graph);
            protect = false;
            size_t i = 0;
            for (auto* item : xml->getChildIterator())
            {
                if (item->getBoolAttribute ("open"))
                {
                    if (hidden) rack->slots[i].reopen = true;
                    else rack->slots[i].show();
                }
                ++i;
            }
        }
        else
        {
            warning = error;
            if (file == working) protect = true;
        }
        loading.deleteFile();
    }
};
}
