#pragma once
// Who gets the K2000's System Exclusive messages. A K2000 answers a request for an object with a message that makes another
// K2000 store that object. So what the editor asks for goes to the editor alone, not to an instrument at the MIDI output.
#include <cstdint>

namespace k2::app {

class ReplyRoute {
public:
    // The longest message that MidiSplit lets through takes 21 s at the speed of MIDI.
    static constexpr double kSeconds = 30;

    void asked() { left_ = kSeconds; }  // a System Exclusive message came from the editor
    bool toEditorOnly(const uint8_t* data) {  // of a message that the K2000 sends
        if (data[0] != 0xF0 || left_ <= 0) return false;
        left_ = kSeconds;  // a list of objects is many messages
        return true;
    }
    void pass(double seconds) {
        if (left_ > 0) left_ -= seconds;
    }

private:
    double left_ = 0;
};

}  // namespace k2::app
