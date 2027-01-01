#pragma once
#include "Session.h"
#include <iostream>

namespace jam {
// A constant source and unity effect make routing errors measurable without a plug-in.
struct Probe : Channel
{
    Probe() : Channel (std::make_shared<Mix>()) {}
    bool acceptsMidi() const override { return true; }
    void processBlock (AudioBuffer<float>& audio, MidiBuffer&) override
    {
        for (int c = 0; c < 2; ++c)
            FloatVectorOperations::fill (audio.getWritePointer (c), 0.25f, audio.getNumSamples());
    }
};

inline bool checkMix()
{
    Rack rack;
    rack.slots.resize (2);
    auto& dry = rack.slots[0];
    auto& fx = rack.slots[1];
    dry.node = rack.graph.addNode (std::make_unique<Probe>());
    fx.node = rack.graph.addNode (std::make_unique<Channel> (std::make_shared<Mix>()));
    for (auto& slot : rack.slots)
        slot.strip = rack.graph.addNode (std::make_unique<Channel> (slot.mix));
    fx.feed = rack.graph.addNode (std::make_unique<Channel> (fx.mix, true));
    rack.wire();
    rack.graph.prepareToPlay (48000, 256);
    AudioBuffer<float> audio (2, 256);
    MidiBuffer midi;
    auto expect = [&] (float left, float right)
    {
        rack.wire();
        for (int i = 0; i < 12; ++i)
        {
            audio.clear();
            rack.graph.processBlock (audio, midi);
        }
        std::cout << audio.getSample (0, 255) << ", " << audio.getSample (1, 255)
                  << " expected " << left << ", " << right << std::endl;
        return std::abs (audio.getSample (0, 255) - left) < 0.001f
            && std::abs (audio.getSample (1, 255) - right) < 0.001f;
    };
    bool ok = expect (0.25f, 0.25f);
    fx.mix->parallel = true;
    fx.mix->send = Decibels::gainToDecibels (0.5f);
    ok &= expect (0.375f, 0.375f);
    dry.mix->mute = true;
    ok &= expect (0.125f, 0.125f);
    dry.mix->mute = false;
    fx.mix->solo = true;
    fx.mix->pan = 1;
    ok &= expect (0, 0.125f);
    fx.bypass = true;
    ok &= expect (0.25f, 0.25f);
    rack.master->low = Decibels::gainToDecibels (2.f);
    ok &= expect (0.5f, 0.5f);
    rack.master->eq = false;
    ok &= expect (0.25f, 0.25f);
    rack.master->mute = true;
    ok &= expect (0, 0);
    rack.graph.releaseResources();
    return ok;
}

inline int check (StringArray paths)
{
    if (! checkMix()) return 8;
    if (paths.isEmpty()) return 0;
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
    xml->setAttribute ("version", 1);
    for (auto* item : xml->getChildIterator())
        for (auto key : {"db", "mute", "solo", "eq", "pan", "high", "mid", "low", "freq", "send", "parallel"})
            item->removeAttribute (key);
    Rack legacy;
    if (restore (legacy, format, *xml, 44100, 512).isNotEmpty()) return 10;
    for (auto& slot : legacy.slots)
        if (slot.mix->parallel || slot.mix->db != 0 || slot.mix->mute) return 11;
    std::cout << "Restored legacy serial rack and " << copy.slots.size() << " devices" << std::endl;
    return peak > 0 && std::isfinite (peak) ? 0 : 4;
}
}
