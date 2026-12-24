#pragma once
// The front panel, drawn 1200 x 560 as in docs/2026-12-24-panel.svg and scaled to the window.
#include <functional>
#include <vector>

#include "Processor.h"
#include "Settings.h"

struct PanelItem {
    const char* id;  // a name of src/k2/buttons.h, a parameter, or "settings"
    float x, y, w, h;
    juce::Rectangle<float> area() const { return {x, y, w, h}; }
};

class Panel : public juce::AudioProcessorEditor, private juce::Timer {
public:
    static constexpr float kWidth = 1200, kHeight = 560;
    explicit Panel(K2Processor&);
    ~Panel() override;

    static const std::vector<PanelItem>& items();
    static juce::Rectangle<float> display() { return {122, 62, 540, 144}; }
    static juce::Rectangle<float> keys() { return {346, 330, 830, 190}; }
    static juce::Rectangle<float> wheel() { return {855, 62, 100, 100}; }
    std::function<void(const k2::app::PanelEvent&)> post;  // to the engine; the checks listen here
    SettingsPage& settingsPage() { return settings_; }
    void timerCallback() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    juce::Point<float> at(const juce::MouseEvent& e) const { return e.position / (float(getWidth()) / kWidth); }
    juce::Rectangle<float> handle(const PanelItem&) const;  // where the slider or wheel is now
    juce::RangedAudioParameter* parameter(const juce::String& id) const { return processor_.params().getParameter(id); }
    void redraw(juce::Rectangle<float>);
    void playKey(juce::Point<float>);  // the key under the mouse, or none
    void release();

    K2Processor& processor_;
    SettingsPage settings_;
    k2::app::Picture picture_;
    juce::Image image_;
    juce::String message_;
    bool on_ = false;  // there is an engine
    std::array<float, 8> shown_{};  // of the parameters

    // What the mouse holds:
    std::vector<int> pressed_;  // codes of the buttons drawn as pressed
    int code_ = -1;             // the button's code, or the pair's
    int key_ = -1;
    juce::RangedAudioParameter* held_ = nullptr;
    float from_ = 0, fromY_ = 0;
    bool turning_ = false;
    float angle_ = 0, turned_ = 0, dial_ = 0;  // the wheel: of the mouse, not yet sent, as drawn
};
