#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace jam {
using namespace juce;
using Graph = AudioProcessorGraph;
using Xml = std::unique_ptr<XmlElement>;

struct Player : AudioProcessorPlayer
{
    std::atomic<float> gain { 0.5f };
    std::atomic<bool> activity { false };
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
    bool reopen = false;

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
    using IO = Graph::AudioGraphIOProcessor;
    static constexpr auto batch = Graph::UpdateKind::none;

    Rack()
    {
        graph.setPlayConfigDetails (0, 2, 44100, 512);
        midi = graph.addNode (std::make_unique<IO> (IO::midiInputNode));
        output = graph.addNode (std::make_unique<IO> (IO::audioOutputNode));
    }

    void wire()
    {
        for (auto c : graph.getConnections()) graph.removeConnection (c, batch);
        if (! slots.empty())
        {
            auto prev = slots.front().node->nodeID;
            graph.addConnection ({{midi->nodeID, Graph::midiChannelIndex},
                                  {prev, Graph::midiChannelIndex}}, batch);
            auto connect = [&] (Graph::NodeID next)
            {
                for (int c = 0; c < 2; ++c)
                    graph.addConnection ({{prev, c}, {next, c}}, batch);
                prev = next;
            };
            for (size_t i = 1; i < slots.size(); ++i)
                if (! slots[i].bypass) connect (slots[i].node->nodeID);
            connect (output->nodeID);
        }
        graph.rebuild();
    }

    void remove (size_t i)
    {
        slots[i].editor.reset();
        graph.removeNode (slots[i].node, batch);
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
        slots.insert (instrument ? slots.begin() : slots.end(),
                      Slot { desc, node, nullptr, state && state->getBoolAttribute ("bypass") });
        wire();
        return {};
    }

    Xml snapshot (float gain)
    {
        auto xml = std::make_unique<XmlElement> ("rack");
        xml->setAttribute ("version", 1);
        xml->setAttribute ("gain", (double) gain);
        for (auto& s : slots)
        {
            auto* item = xml->createNewChildElement ("device");
            item->addChildElement (s.desc.createXml().release());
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
