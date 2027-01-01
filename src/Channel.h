#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace jam {
using namespace juce;

struct Meter
{
    std::atomic<float> peak[2] {};
    std::atomic<float> rackPeak[2] {};
    void measure (const AudioBuffer<float>& audio)
    {
        for (int c = 0; c < jmin (2, audio.getNumChannels()); ++c)
        {
            auto value = audio.getMagnitude (c, 0, audio.getNumSamples());
            if (value > rackPeak[c].load()) rackPeak[c] = value;
            if (value > peak[c].load()) peak[c] = value;
        }
    }
};

struct Mix
{
    std::atomic<float> high {0}, mid {0}, freq {1000}, low {0}, pan {0}, db {0}, send {-12};
    std::atomic<bool> eq {true}, silent {false};
    bool mute = false, solo = false, parallel = false;
    Meter meter;

    void save (XmlElement& x) const
    {
        x.setAttribute ("high", high.load());
        x.setAttribute ("mid", mid.load());
        x.setAttribute ("freq", freq.load());
        x.setAttribute ("low", low.load());
        x.setAttribute ("pan", pan.load());
        x.setAttribute ("db", db.load());
        x.setAttribute ("send", send.load());
        x.setAttribute ("eq", eq.load());
        x.setAttribute ("mute", mute);
        x.setAttribute ("solo", solo);
        x.setAttribute ("parallel", parallel);
    }

    void load (const XmlElement& x)
    {
        auto read = [&] (const char* key, float lo, float hi, float def = 0)
        {
            return jlimit (lo, hi, (float) x.getDoubleAttribute (key, def));
        };
        high = read ("high", -15, 15);
        mid = read ("mid", -15, 15);
        freq = read ("freq", 100, 8000, 1000);
        low = read ("low", -15, 15);
        pan = read ("pan", -1, 1);
        db = read ("db", -80, 6);
        send = read ("send", -80, 0, -12);
        eq = x.getBoolAttribute ("eq", true);
        mute = x.getBoolAttribute ("mute");
        solo = x.getBoolAttribute ("solo");
        parallel = x.getBoolAttribute ("parallel");
    }
};

struct Channel : AudioProcessor
{
    std::shared_ptr<Mix> mix;
    bool feed;
    SingleThreadedIIRFilter filters[2][3];
    float previous[2] {};
    std::array<float, 4> cached {};
    double rate = 44100;

    Channel (std::shared_ptr<Mix> m, bool sendOnly = false)
        : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::stereo(), true)
                                          .withOutput ("Out", AudioChannelSet::stereo(), true)),
          mix (std::move (m)), feed (sendOnly) {}

    float level (int c) const
    {
        if (feed) return Decibels::decibelsToGain (mix->send.load(), -80.f);
        if (mix->silent) return 0;
        auto balance = mix->pan.load() * (c == 0 ? 1.f : -1.f);
        return Decibels::decibelsToGain (mix->db.load(), -80.f) * (1 - jmax (0.f, balance));
    }

    void prepareToPlay (double hz, int) override
    {
        rate = hz;
        cached = {};
        for (int c = 0; c < 2; ++c)
        {
            previous[c] = level (c);
            for (auto& filter : filters[c]) filter.reset();
        }
    }

    void processBlock (AudioBuffer<float>& audio, MidiBuffer&) override
    {
        ScopedNoDenormals guard;
        const bool enabled = ! feed && mix->eq.load();
        const std::array<float, 4> params {mix->low.load(), mix->mid.load(), mix->high.load(), mix->freq.load()};
        if (! enabled) cached = {};
        else if (params != cached)
        {
            for (int i = 0; i < 3; ++i)
            {
                if (cached[i] == params[i] && (i != 1 || cached[3] == params[3])) continue;
                if (params[i] == 0) continue;
                auto gain = Decibels::decibelsToGain (params[i]);
                auto coeff = i == 0 ? IIRCoefficients::makeLowShelf (rate, 80, 0.707, gain)
                           : i == 1 ? IIRCoefficients::makePeakFilter (rate, jmin (rate * 0.45, (double) params[3]), 1, gain)
                                    : IIRCoefficients::makeHighShelf (rate, jmin (rate * 0.45, 12000.0), 0.707, gain);
                for (auto& pair : filters)
                {
                    if (cached[i] == 0) pair[i].reset();
                    pair[i].setCoefficients (coeff);
                }
            }
            cached = params;
        }
        for (int c = 0; c < 2; ++c)
        {
            if (enabled)
                for (int i = 0; i < 3; ++i)
                    if (params[i] != 0) filters[c][i].processSamples (audio.getWritePointer (c), audio.getNumSamples());
            auto target = level (c);
            audio.applyGainRamp (c, 0, audio.getNumSamples(), previous[c], target);
            previous[c] = target;
        }
        if (! feed) mix->meter.measure (audio);
    }

    const String getName() const override { return "Channel"; }
    void releaseResources() override {}
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    bool hasEditor() const override { return false; }
    AudioProcessorEditor* createEditor() override { return nullptr; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}
    void getStateInformation (MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};
}
