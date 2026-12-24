#pragma once
// The plugin: finds the ROMs, keeps the K2000's memory, and plays the engine.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <limits>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "app/engine.h"
#include "app/host_clock.h"

inline constexpr const char* kOsVersion = "1.0C";

class K2Processor : public juce::AudioProcessor, private juce::Timer {
public:
    // standalone: the memory lives in a file, saved every minute and on close. Else it lives in the DAW's project.
    explicit K2Processor(bool standalone = juce::PluginHostType::getPluginLoadedAs() == wrapperType_Standalone);
    ~K2Processor() override;

    // Any thread. f(Engine&) runs while the engine can't be exchanged; false: there is none yet.
    template <class F> bool withEngine(F&& f) {
        const juce::ScopedLock lock(engineLock_);
        if (engine_) f(*engine_);
        return engine_ != nullptr;
    }
    juce::String message();  // why there is no engine, or what is wrong with the memory; empty when all is well
    bool setRomFolder(const juce::File& folder, juce::String& err);
    juce::File romFolder();
    void restartMachine();  // power off and on; the memory stays
    void eraseMemory();     // back to factory memory
    juce::AudioProcessorValueTreeState& params() { return params_; }
    juce::PropertiesFile& settings() { return settings_; }
    bool isStandalone() const { return standalone_; }
    void timerCallback() override;  // every 2 s

    const juce::String getName() const override { return "K2000 Reborn"; }
    void prepareToPlay(double rate, int maxBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }  // the machine never stops
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

private:
    using Bytes = std::vector<uint8_t>;
    static BusesProperties buses();
    // ram empty: the project's, the memory file's, or the factory's (its file's, if not given). stateLock_ is held
    void start(Bytes ram, Bytes factory = {});
    void makeFactoryRam(k2::Roms roms);
    Bytes currentRam();
    bool saveMemory();
    juce::File file(const char* name) const { return folder_.getChildFile(name); }

    const bool standalone_;
    const juce::File folder_;
    juce::PropertiesFile settings_;
    juce::AudioProcessorValueTreeState params_;
    std::array<std::atomic<float>*, k2::kControls> controls_;
    std::atomic<float>* volume_;

    juce::InterProcessLock window_;  // of the standalone that saves the memory file
    const bool first_;               // this one
    int ticks_ = 0;                  // of the timer

    std::recursive_mutex stateLock_;  // all below
    juce::String triedFolder_;        // without all ROMs in it
    bool unread_ = false;             // the memory file is there but could not be read: hands off
    juce::String message_, note_;     // what stops the engine; what the user should know about the memory
    juce::String projectOs_, projectMemory_;  // as the project had it, while no engine holds it
    std::thread worker_;
    bool working_ = false;
    double rate_ = 48000;

    juce::CriticalSection engineLock_;  // with the callback lock: for the exchange of the engine
    std::unique_ptr<k2::app::Engine> engine_;
    k2::app::HostClock clock_;
    juce::MidiBuffer in_, out_;
};
