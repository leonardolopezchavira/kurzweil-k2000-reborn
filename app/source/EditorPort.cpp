#include "EditorPort.h"

#if JUCE_MAC && JucePlugin_Build_Standalone
#include <juce_audio_utils/juce_audio_utils.h>  // what the next one needs

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

EditorPort::~EditorPort() {
    if (in_) in_->stop();
    if (out_) out_->stopBackgroundThread();
}

bool EditorPort::open() {
#if JUCE_MAC
    in_ = juce::MidiInput::createNewDevice(kName, this);
    out_ = juce::MidiOutput::createNewDevice(kName);
    if (in_ && out_) {
        out_->startBackgroundThread();
        in_->start();
        return true;
    }
    in_.reset();  // one alone would be a connection without answers
    out_.reset();
#endif
    return false;
}

void EditorPort::keepApart() const {
#if JUCE_MAC && JucePlugin_Build_Standalone
    auto* app = juce::StandalonePluginHolder::getInstance();
    if (!app || !in_) return;
    auto& devices = app->deviceManager;
    // To its own list, the port that sends is an input, and the one that receives an output.
    for (const auto& d : juce::MidiInput::getAvailableDevices())
        if (d.name == kName && devices.isMidiInputDeviceEnabled(d.identifier)) devices.setMidiInputDeviceEnabled(d.identifier, false);
    if (const auto* o = devices.getDefaultMidiOutput(); o && o->getName() == kName) {
        devices.setDefaultMidiOutputDevice({});
        app->player.setMidiOutput(nullptr);
    }
#endif
}

void EditorPort::prepare(double rate) {
    rate_ = rate;
    arrived_.reset(rate);
}

void EditorPort::send(const juce::MidiBuffer& block) {
    if (out_ && !block.isEmpty()) out_->sendBlockOfMessages(block, juce::Time::getMillisecondCounterHiRes(), rate_);
}
