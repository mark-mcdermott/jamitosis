#pragma once
#include "Channel.h"

namespace jam {
using namespace juce;
using Graph = AudioProcessorGraph;
using Xml = std::unique_ptr<XmlElement>;

struct Player : AudioProcessorPlayer
{
    std::atomic<float> gain { 0.5f };
    std::atomic<unsigned> held[128] {};
    std::atomic<bool> activity { false };
    Meter meter;
    float last = 0;
    std::atomic<bool> muted { true };
    String preferred;

    void audioDeviceAboutToStart (AudioIODevice* device) override
    {
        // JUCE may open the system default after hot unplug. Keep it silent.
        if (preferred.isEmpty()) preferred = device->getName();
        muted = preferred != device->getName();
        last = 0;
        AudioProcessorPlayer::audioDeviceAboutToStart (device);
    }

    void handleIncomingMidiMessage (MidiInput* source, const MidiMessage& msg) override
    {
        activity = true;
        // Mirror physical keys for display without echoing MIDI into the player.
        if (msg.getChannel() > 0)
        {
            const unsigned mask = 1u << (msg.getChannel()-1);
            if (msg.isNoteOn()) held[msg.getNoteNumber()].fetch_or (mask);
            else if (msg.isNoteOff()) held[msg.getNoteNumber()].fetch_and (~mask);
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                for (auto& key : held) key.fetch_and (~mask);
        }
        AudioProcessorPlayer::handleIncomingMidiMessage (source, msg);
    }

    void audioDeviceIOCallbackWithContext (const float* const* in, int ni, float* const* out,
                                          int no, int n, const AudioIODeviceCallbackContext& ctx) override
    {
        AudioProcessorPlayer::audioDeviceIOCallbackWithContext (in, ni, out, no, n, ctx);
        auto target = gain.load();
        AudioBuffer<float> buffer (out, no, n);
        if (muted.load()) { buffer.clear(); last = 0; return; }
        buffer.applyGainRamp (0, n, last, target);
        last = target;
        meter.measure (buffer);
    }

    void panic()
    {
        for (int ch = 1; ch <= 16; ++ch)
            for (auto msg : { MidiMessage::controllerEvent (ch, 64, 0),
                              MidiMessage::allNotesOff (ch), MidiMessage::allSoundOff (ch) })
            {
                msg.setTimeStamp (Time::getMillisecondCounterHiRes() / 1000.0);
                handleIncomingMidiMessage (nullptr, msg);
            }
    }
};

struct Editor : DocumentWindow
{
    Editor (AudioProcessor& p) : DocumentWindow (p.getName(), Colours::black, closeButton)
    {
        setUsingNativeTitleBar (true);
        auto* ui = p.createEditorIfNeeded();
        if (! ui) ui = new GenericAudioProcessorEditor (p);
        setContentOwned (ui, true);
        centreWithSize (getWidth(), getHeight());
    }
    void closeButtonPressed() override { setVisible (false); }
};

struct Slot
{
    PluginDescription desc;
    Graph::Node::Ptr node;
    std::unique_ptr<Editor> editor;
    bool bypass = false;
    bool reopen = false, folded = false;
    std::shared_ptr<Mix> mix = std::make_shared<Mix>();
    Graph::Node::Ptr strip, feed;

    String alias, program;

    String title() const
    {
        if (alias.isNotEmpty()) return alias;
        return program.isNotEmpty() ? program : desc.name;
    }

    bool refreshTitle()
    {
        if (! desc.name.containsIgnoreCase ("Kontakt") || alias.isNotEmpty()) return false;
        auto* p = node->getProcessor();
        const auto index = p->getCurrentProgram();
        auto reported = isPositiveAndBelow (index, p->getNumPrograms()) ? p->getProgramName (index).trim() : String();
        if (reported.startsWithIgnoreCase ("MIDI channel ") || reported.startsWithIgnoreCase ("Kontakt") || reported.startsWithIgnoreCase ("Program ")
            || reported.equalsIgnoreCase ("Default") || reported.equalsIgnoreCase ("Init")) reported.clear();
        if (reported == program) return false;
        program = reported;
        return true;
    }

    void hideEditor()
    {
        if (editor && editor->isVisible())
        {
            reopen = true;
            editor->setVisible (false);
        }
    }

    void show()
    {
        reopen = false;
        if (! editor) editor = std::make_unique<Editor> (*node->getProcessor());
        editor->setVisible (true);
        editor->toFront (true);
    }
};

struct Rack
{
    Graph graph;
    Graph::Node::Ptr midi, output;
    std::vector<Slot> slots;
    bool foldInserts = false, foldReturns = false;
    std::shared_ptr<Mix> master = std::make_shared<Mix>();
    Graph::Node::Ptr bus;
    using IO = Graph::AudioGraphIOProcessor;
    static constexpr auto batch = Graph::UpdateKind::none;

    Rack()
    {
        graph.setPlayConfigDetails (0, 2, 44100, 512);
        bus = graph.addNode (std::make_unique<Channel> (master));
        midi = graph.addNode (std::make_unique<IO> (IO::midiInputNode));
        output = graph.addNode (std::make_unique<IO> (IO::audioOutputNode));
    }

    void wire()
    {
        for (auto c : graph.getConnections()) graph.removeConnection (c, batch);
        if (! slots.empty())
        {
            auto& dry = slots.front();
            graph.addConnection ({{midi->nodeID, Graph::midiChannelIndex},
                                  {dry.node->nodeID, Graph::midiChannelIndex}}, batch);
            auto link = [&] (const Graph::Node::Ptr& from, const Graph::Node::Ptr& to)
            {
                for (int c = 0; c < 2; ++c)
                    graph.addConnection ({{from->nodeID, c}, {to->nodeID, c}}, batch);
            };
            bool soloPaths = dry.mix->solo, soloInserts = false;
            for (size_t i = 1; i < slots.size(); ++i)
            {
                auto& fx = slots[i];
                if (! fx.bypass && fx.mix->solo)
                    (fx.mix->parallel ? soloPaths : soloInserts) = true;
            }

            // Serial inserts form one source. Each return taps it pre-fader.
            auto source = dry.node;
            for (size_t i = 1; i < slots.size(); ++i)
            {
                auto& fx = slots[i];
                if (fx.bypass || fx.mix->parallel || fx.mix->mute || (soloInserts && ! fx.mix->solo)) continue;
                fx.mix->silent = false;
                link (source, fx.node);
                link (fx.node, fx.strip);
                source = fx.strip;
            }
            dry.mix->silent = dry.mix->mute || (soloPaths && ! dry.mix->solo);
            link (source, dry.strip);
            link (dry.strip, bus);
            for (size_t i = 1; i < slots.size(); ++i)
            {
                auto& fx = slots[i];
                if (fx.bypass || ! fx.mix->parallel) continue;
                fx.mix->silent = fx.mix->mute || (soloPaths && ! fx.mix->solo);
                link (source, fx.feed);
                link (fx.feed, fx.node);
                link (fx.node, fx.strip);
                link (fx.strip, bus);
            }
            master->silent = master->mute;
            link (bus, output);
        }
        graph.rebuild();
    }

    void remove (size_t i)
    {
        slots[i].editor.reset();
        graph.removeNode (slots[i].node, batch);
        graph.removeNode (slots[i].strip, batch);
        if (slots[i].feed) graph.removeNode (slots[i].feed, batch);
        slots.erase (slots.begin() + (int) i);
    }

    String insert (VST3PluginFormat& format, const PluginDescription& desc, bool instrument,
                   double rate, int block, const XmlElement* state = nullptr)
    {
        String error;
        auto p = format.createInstanceFromDescription (desc, rate, block, error);
        if (! p) return error.isEmpty() ? "Cannot open " + desc.name : error;
        p->disableNonMainBuses();
        auto layout = p->getBusesLayout();
        if (layout.outputBuses.isEmpty() || (instrument ? ! p->acceptsMidi() : layout.inputBuses.isEmpty()))
            return "Choose a stereo " + String (instrument ? "MIDI instrument" : "effect");
        layout.outputBuses.set (0, AudioChannelSet::stereo());
        if (! instrument) layout.inputBuses.set (0, AudioChannelSet::stereo());
        if (! p->setBusesLayout (layout)) return "Stereo layout unavailable for " + desc.name;
        if (state)
        {
            MemoryBlock data;
            if (! data.fromBase64Encoding (state->getStringAttribute ("state"))) return "Invalid patch data";
            if (data.getSize()) p->setStateInformation (data.getData(), (int) data.getSize());
        }
        if (instrument && ! slots.empty()) remove (0);
        auto node = graph.addNode (std::move (p), {}, batch);
        Slot slot {desc, node, nullptr, state && state->getBoolAttribute ("bypass")};
        if (state) slot.mix->load (*state);
        if (state) slot.alias = state->getStringAttribute ("alias");
        if (instrument) slot.refreshTitle();
        slot.folded = state && state->getBoolAttribute ("folded");
        slot.strip = graph.addNode (std::make_unique<Channel> (slot.mix), {}, batch);
        if (! instrument) slot.feed = graph.addNode (std::make_unique<Channel> (slot.mix, true), {}, batch);
        slots.insert (instrument ? slots.begin() : slots.end(), std::move (slot));
        wire();
        return {};
    }

    Xml snapshot (float gain)
    {
        auto xml = std::make_unique<XmlElement> ("rack");
        xml->setAttribute ("version", 2);
        master->save (*xml);
        xml->setAttribute ("foldInserts", foldInserts);
        xml->setAttribute ("foldReturns", foldReturns);
        xml->setAttribute ("gain", (double) gain);
        for (auto& s : slots)
        {
            auto* item = xml->createNewChildElement ("device");
            item->addChildElement (s.desc.createXml().release());
            s.mix->save (*item);
            if (s.alias.isNotEmpty()) item->setAttribute ("alias", s.alias);
            item->setAttribute ("folded", s.folded);
            item->setAttribute ("bypass", s.bypass);
            item->setAttribute ("open", s.reopen || (s.editor && s.editor->isVisible()));
            MemoryBlock data;
            s.node->getProcessor()->getStateInformation (data);
            item->setAttribute ("state", data.toBase64Encoding());
        }
        return xml;
    }
};
}
