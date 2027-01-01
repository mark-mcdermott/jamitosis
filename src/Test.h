#pragma once
#include "Session.h"
#include <iostream>

namespace jam {
inline int check (StringArray paths)
{
    VST3PluginFormat format;
    Rack rack;
    for (auto path : paths)
    {
        OwnedArray<PluginDescription> types;
        format.findAllTypesForFile (types, path);
        if (types.isEmpty()) return 2;
        auto error = rack.insert (format, *types[0], rack.slots.empty(), 44100, 512);
        if (error.isNotEmpty()) { std::cerr << error << std::endl; return 3; }
    }
    rack.graph.prepareToPlay (44100, 512);
    AudioBuffer<float> audio (2, 512);
    MidiBuffer events;
    events.addEvent (MidiMessage::noteOn (1, 48, (uint8) 96), 0);
    float peak = 0;
    for (int i = 0; i < 100; ++i)
    {
        audio.clear();
        if (i == 50) events.addEvent (MidiMessage::noteOff (1, 48), 0);
        rack.graph.processBlock (audio, events);
        events.clear();
        peak = jmax (peak, audio.getMagnitude (0, 512));
    }
    std::cout << "Devices " << rack.slots.size() << " peak " << peak << std::endl;
    rack.graph.releaseResources();
    auto xml = parseXML (rack.snapshot (0.5f)->toString());
    Rack copy;
    if (! xml || restore (copy, format, *xml, 44100, 512).isNotEmpty() || copy.slots.size() != rack.slots.size()) return 5;
    std::cout << "Restored " << copy.slots.size() << " devices" << std::endl;
    return peak > 0 && std::isfinite (peak) ? 0 : 4;
}
}
