#include "Processor.h"

#include "Panel.h"
#include "app/rom_id.h"

namespace {

using Bytes = std::vector<uint8_t>;

Bytes load(const juce::File& file) {
    juce::MemoryBlock data;
    if (!file.existsAsFile() || !file.loadFileAsData(data)) return {};
    const auto* p = static_cast<const uint8_t*>(data.getData());
    return {p, p + data.getSize()};
}

bool save(const juce::File& file, const Bytes& data) {  // whole or not at all
    juce::TemporaryFile temporary(file);
    return file.getParentDirectory().createDirectory().wasOk() && temporary.getFile().replaceWithData(data.data(), data.size()) &&
           temporary.overwriteTargetFileWithTemporary();
}

// Every file in the folder and one level below, whatever its name. Returns the names of the ROMs not found.
juce::StringArray findRoms(const juce::File& folder, k2::Roms& roms) {
    juce::StringArray missing;
    for (const char* name : k2::app::kRomNames)
        if (k2::app::romSlot(roms, name)) missing.add(name);
    if (!folder.isDirectory()) return missing;
    auto files = folder.findChildFiles(juce::File::findFiles, false);
    for (const auto& below : folder.findChildFiles(juce::File::findDirectories, false))
        files.addArray(below.findChildFiles(juce::File::findFiles, false));
    for (const auto& f : files) {
        const auto size = f.getSize();
        if (size > 0x100000 || size < 1024 || !juce::isPowerOfTwo(size)) continue;
        Bytes data = load(f);
        if (const char* name = k2::app::romName(data)) {
            if (auto* slot = k2::app::romSlot(roms, name)) *slot = std::move(data);
            missing.removeString(name);
        }
        if (missing.isEmpty()) break;
    }
    return missing;
}

juce::File settingsFolder() {
    const auto other = juce::SystemStats::getEnvironmentVariable("K2_SETTINGS_DIR", {});  // for the checks
    return other.isNotEmpty() ? juce::File(other)
                              : juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("K2000 Reborn");
}

juce::PropertiesFile::Options settingsOptions() {
    juce::PropertiesFile::Options o;
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    o.millisecondsBeforeSaving = 0;
    return o;
}

constexpr const char* kControlIds[] = {"pitchWheel", "modWheel", "dataSlider", "pressure", "controlPedal", "footSwitch1", "footSwitch2"};
static_assert(std::size(kControlIds) == size_t(k2::kControls));  // in the order of k2::Control

juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    const char* const names[] = {"Pitch Wheel", "Mod Wheel", "Data Slider", "Pressure", "Control Pedal", "Foot Switch 1", "Foot Switch 2"};
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("volume", 1), "Volume", 0.f, 1.f, 1.f));
    for (size_t i = 0; i < std::size(kControlIds); ++i) {
        const juce::ParameterID id(kControlIds[i], 1);
        if (i < size_t(k2::Control::FootSwitch1))
            l.add(std::make_unique<juce::AudioParameterFloat>(id, names[i], 0.f, 1.f, i ? 0.f : .5f));
        else
            l.add(std::make_unique<juce::AudioParameterBool>(id, names[i], false));
    }
    return l;
}

constexpr int kMidiBuffer = 1 << 17;  // bytes set aside, so that a block's MIDI needs no memory
constexpr const char *kMemoryFile = "memory-1.0C.nv", *kFactoryFile = "factory-1.0C.nv";
const size_t kRamSize = 0x42000;

}  // namespace

juce::AudioProcessor::BusesProperties K2Processor::buses() {
    auto b = BusesProperties().withOutput("Mix", juce::AudioChannelSet::stereo(), true);
    for (const char* name : {"A", "B", "C", "D"}) b = b.withOutput(name, juce::AudioChannelSet::stereo(), false);
    return b;
}

K2Processor::K2Processor(bool standalone)
    : AudioProcessor(buses()), standalone_(standalone), folder_(settingsFolder()),
      settings_(folder_.getChildFile("settings.xml"), settingsOptions()), params_(*this, nullptr, "PARAMETERS", layout()),
      window_("K2000 Reborn " + juce::String::toHexString(folder_.hashCode64())), first_(standalone && window_.enter(0)) {
    for (size_t i = 0; i < controls_.size(); ++i) controls_[i] = params_.getRawParameterValue(kControlIds[i]);
    volume_ = params_.getRawParameterValue("volume");
    in_.ensureSize(kMidiBuffer);
    out_.ensureSize(kMidiBuffer);
    startTimer(2000);
}

K2Processor::~K2Processor() {
    stopTimer();
    if (worker_.joinable()) worker_.join();
    saveMemory();
}

juce::String K2Processor::message() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    if (message_.isNotEmpty() || note_.isNotEmpty()) return message_.isNotEmpty() ? message_ : note_;
    return standalone_ && !first_ ? "K2000 Reborn is already open. Changes to the memory are not saved in this window." : "";
}

juce::File K2Processor::romFolder() {
    const auto path = settings_.getValue("romFolder");
    return juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File();
}

bool K2Processor::setRomFolder(const juce::File& folder, juce::String& err) {
    k2::Roms roms;
    const auto missing = findRoms(folder, roms);
    if (!missing.isEmpty()) {
        err = "Not in this folder: " + missing.joinIntoString(", ");
        return false;
    }
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    settings_.reload();  // another instance may have changed something else
    settings_.setValue("romFolder", folder.getFullPathName());
    if (!engine_) start({});
    return true;
}

void K2Processor::timerCallback() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    if (++ticks_ % 30 == 0) saveMemory();
    if (engine_ || message_.isEmpty()) return;
    settings_.reload();  // another instance may have chosen the folder
    if (romFolder().getFullPathName() != triedFolder_) start({});
}

// The memory of the machine now running, or nothing.
K2Processor::Bytes K2Processor::currentRam() {
    const juce::ScopedLock lock(getCallbackLock());
    return engine_ ? engine_->ram() : Bytes{};
}

bool K2Processor::saveMemory() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    if (!first_ || unread_) return true;
    const Bytes ram = currentRam();
    const bool good = ram.empty() || save(file(kMemoryFile), ram);
    const juce::String problem = "The memory could not be saved to " + file(kMemoryFile).getFullPathName();
    if (!good) note_ = problem;
    else if (note_ == problem) note_ = {};
    return good;
}

void K2Processor::restartMachine() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    start(currentRam());
}

void K2Processor::eraseMemory() {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    projectOs_ = projectMemory_ = note_ = {};
    unread_ = false;
    if (first_) file(kMemoryFile).deleteFile();
    start(load(file(kFactoryFile)));
}

void K2Processor::start(Bytes ram, Bytes factory) {
    if (working_) return;  // the worker starts it
    k2::Roms roms;
    settings_.reload();  // another instance may have chosen the folder
    const auto folder = romFolder();
    const auto missing = findRoms(folder, roms);
    if (!missing.isEmpty()) {
        triedFolder_ = folder.getFullPathName();
        message_ = folder == juce::File() ? juce::String("Choose the folder with the K2000's ROM files.")
                                          : "Not in " + folder.getFullPathName() + ": " + missing.joinIntoString(", ");
        return;
    }
    if (ram.empty() && projectMemory_.isNotEmpty()) {
        juce::MemoryOutputStream packed;
        juce::MemoryBlock data;
        if (projectOs_ == kOsVersion && juce::Base64::convertFromBase64(packed, projectMemory_)) {
            juce::MemoryInputStream in(packed.getData(), packed.getDataSize(), false);
            juce::GZIPDecompressorInputStream(in).readIntoMemoryBlock(data, juce::ssize_t(kRamSize + 1));
        }
        if (data.getSize() == kRamSize) {
            const auto* p = static_cast<const uint8_t*>(data.getData());
            ram.assign(p, p + data.getSize());
        } else {
            note_ = (projectOs_ == kOsVersion ? juce::String("The memory in this project is damaged.")
                                              : "The memory in this project is from OS " + projectOs_ + ".") +
                    " It stays in the project as it is; changes are not saved until you erase the memory.";
        }
    }
    if (ram.empty() && standalone_) {
        const auto f = file(kMemoryFile);
        ram = load(f);
        unread_ = ram.empty() && f.getSize() > 0;
        if (!unread_ && f.existsAsFile() && ram.size() != kRamSize) {
            const auto old = file((juce::String(kMemoryFile) + ".old").toRawUTF8()).getNonexistentSibling();
            unread_ = first_ && !f.moveFileTo(old);
            if (!unread_) note_ = "The memory file was not usable. It is kept as " + (first_ ? old : f).getFileName();
            ram.clear();
        }
        if (unread_) note_ = f.getFullPathName() + " could not be read. Changes are not saved until you start the app again or erase the memory.";
    }
    if (ram.empty()) ram = factory.empty() ? load(file(kFactoryFile)) : std::move(factory);
    if (ram.size() != kRamSize) {
        message_ = "First start: setting up the memory. This takes a few seconds.";
        working_ = true;
        if (worker_.joinable()) worker_.join();
        worker_ = std::thread([this, roms = std::move(roms)]() mutable { makeFactoryRam(std::move(roms)); });
        return;
    }
    std::string err;
    auto fresh = k2::app::Engine::create(roms, ram, {}, err);
    if (!fresh) {
        message_ = juce::String(err);
        return;
    }
    if (note_.isEmpty()) projectOs_ = projectMemory_ = {};  // the engine holds it now
    message_ = {};
    fresh->prepare(rate_);
    const juce::ScopedLock engine(engineLock_), callback(getCallbackLock());
    engine_.swap(fresh);
}

void K2Processor::makeFactoryRam(k2::Roms roms) {
    std::string err;
    const Bytes ram = k2::app::Engine::factoryRam(roms, err);
    if (!ram.empty()) save(file(kFactoryFile), ram);  // if it can't be saved, the next start makes it again
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    working_ = false;
    if (ram.empty()) message_ = juce::String(err);
    else start({}, ram);
}

void K2Processor::prepareToPlay(double rate, int) {
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    rate_ = rate > 0 ? rate : 48000;
    setLatencySamples(k2::app::Engine::latency(rate_));
    if (engine_) {
        const juce::ScopedLock callback(getCallbackLock());
        engine_->prepare(rate_);
    } else {
        start({});
    }
}

bool K2Processor::isBusesLayoutSupported(const BusesLayout& l) const {
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (const auto& set : l.outputBuses)
        if (!set.isDisabled() && set != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void K2Processor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    const juce::ScopedNoDenormals noDenormals;
    const juce::ScopedLock lock(getCallbackLock());  // the host's wrapper holds it already
    const int frames = audio.getNumSamples();
    if (!engine_) {
        audio.clear();
        midi.clear();
        return;
    }
    in_.clear();
    out_.clear();
    if (!standalone_)
        if (auto* head = getPlayHead())
            if (const auto at = head->getPosition())
                clock_.run(at->getIsPlaying() && at->getPpqPosition() && at->getBpm(), at->getPpqPosition().orFallback(0),
                           at->getBpm().orFallback(0) / 60 / rate_, frames,
                           [this](int frame, const uint8_t* data, int size) { in_.addEvent(data, size, frame); });
    in_.addEvents(midi, 0, -1, 0);

    engine_->setVolume(volume_->load());
    for (size_t i = 0; i < controls_.size(); ++i)
        engine_->set(k2::Control(i), juce::roundToInt(controls_[i]->load() * (i == size_t(k2::Control::PitchWheel) ? 16383 : 127)));

    int done = 0;
    const auto render = [&](int until) {
        if (until <= done) return;
        float* out[10] = {};
        for (int bus = 0; bus < getBusCount(false); ++bus)
            for (int side = 0; side < 2 && getBus(false, bus)->isEnabled(); ++side) {
                const int channel = getChannelIndexInProcessBlockBuffer(false, bus, side);
                if (channel < audio.getNumChannels()) out[2 * bus + side] = audio.getWritePointer(channel, done);
            }
        engine_->render(out, until - done);
        engine_->midiOut([&](int frame, const uint8_t* data, int size) { out_.addEvent(data, size, done + frame); });
        done = until;
    };
    for (const auto event : in_) {
        render(std::min(event.samplePosition, frames));
        engine_->midi(event.data, event.numBytes);
    }
    render(frames);
    midi.clear();
    midi.addEvents(out_, 0, -1, 0);
}

// Goes on running, so that keys released meanwhile don't hang.
void K2Processor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    processBlock(audio, midi);
    audio.clear();
}

juce::AudioProcessorEditor* K2Processor::createEditor() { return new Panel(*this); }
bool K2Processor::hasEditor() const { return true; }

void K2Processor::getStateInformation(juce::MemoryBlock& to) {
    juce::XmlElement xml("K2000Reborn");
    xml.setAttribute("version", 1);
    xml.addChildElement(params_.copyState().createXml().release());
    if (!standalone_) {
        const std::lock_guard<std::recursive_mutex> lock(stateLock_);
        juce::String os = projectOs_, memory = projectMemory_;
        if (memory.isEmpty()) {
            const Bytes ram = currentRam();
            if (!ram.empty()) {
                juce::MemoryOutputStream packed;
                juce::GZIPCompressorOutputStream(packed, 6).write(ram.data(), ram.size());
                os = kOsVersion;
                memory = juce::Base64::toBase64(packed.getData(), packed.getDataSize());
            }
        }
        if (memory.isNotEmpty()) {
            auto* m = xml.createNewChildElement("MEMORY");
            m->setAttribute("os", os);
            m->addTextElement(memory);
        }
    }
    copyXmlToBinary(xml, to);
}

void K2Processor::setStateInformation(const void* data, int size) {
    const auto xml = getXmlFromBinary(data, size);
    if (!xml || !xml->hasTagName("K2000Reborn")) return;
    if (const auto* p = xml->getChildByName(params_.state.getType())) params_.replaceState(juce::ValueTree::fromXml(*p));
    if (standalone_) return;
    const std::lock_guard<std::recursive_mutex> lock(stateLock_);
    const auto* m = xml->getChildByName("MEMORY");
    projectOs_ = m ? m->getStringAttribute("os") : juce::String();
    projectMemory_ = m ? m->getAllSubText() : juce::String();
    note_ = {};
    if (m) start({});
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new K2Processor(); }
