#pragma once
// The standalone app's own MIDI input and output, "K2000 Reborn", which other programs on this Mac can connect to without
// a MIDI interface. The devices of the Options button work beside it.
#include <juce_audio_devices/juce_audio_devices.h>

#include <memory>

class EditorPort : private juce::MidiInputCallback {
public:
    static constexpr const char* kName = "K2000 Reborn";
    ~EditorPort() override;

    bool open();                // makes the two ports; false: not here (macOS only), or another window has them
    void keepApart() const;     // takes the app's own ports out of its Options, where they would connect it to itself
    void prepare(double rate);  // before the first read(), and with the audio stopped

    // Audio thread:
    void read(juce::MidiBuffer& to, int frames) { arrived_.removeNextBlockOfMessages(to, frames); }
    void send(const juce::MidiBuffer& block);
    juce::MidiMessageCollector& arrived() { return arrived_; }  // for tests

private:
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& m) override { arrived_.addMessageToQueue(m); }
    juce::MidiMessageCollector arrived_;
    double rate_ = 48000;
    std::unique_ptr<juce::MidiInput> in_;
    std::unique_ptr<juce::MidiOutput> out_;
};
