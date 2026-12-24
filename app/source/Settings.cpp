#include "Settings.h"

#include "Processor.h"

SettingsPage::SettingsPage(K2Processor& p) : processor_(p) {
    for (auto* b : {&folder_, &restart_, &erase_, &close_}) addAndMakeVisible(b);
    folder_.onClick = [this] { chooseFolder(); };
    restart_.onClick = [this] {
        processor_.restartMachine();
        setVisible(false);
    };
    erase_.onClick = [this] {
        const juce::Component::SafePointer<SettingsPage> self(this);
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Erase memory",
                                           "Your own programs, setups and songs in the K2000's memory will be lost. This cannot be undone.",
                                           "Erase", "Cancel", this, juce::ModalCallbackFunction::create([self](int ok) {
                                               if (!ok || !self) return;
                                               self->processor_.eraseMemory();
                                               self->setVisible(false);
                                           }));
    };
    close_.onClick = [this] { setVisible(false); };
}

void SettingsPage::open() {
    error_ = {};
    const bool on = processor_.withEngine([](k2::app::Engine&) {});
    restart_.setEnabled(on);
    erase_.setEnabled(on);
    setVisible(true);
    repaint();
}

void SettingsPage::chooseFolder() {
    chooser_ = std::make_unique<juce::FileChooser>("The folder with the K2000's ROM files", processor_.romFolder());
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this](const juce::FileChooser& c) {
        if (c.getResult() == juce::File()) return;
        error_ = {};
        if (processor_.setRomFolder(c.getResult(), error_)) setVisible(false);
        repaint();
    });
}

void SettingsPage::resized() {
    folder_.setBounds(80, 130, 220, 32);
    restart_.setBounds(80, 250, 220, 32);
    erase_.setBounds(80, 300, 220, 32);
    close_.setBounds(1000, 490, 120, 32);
}

void SettingsPage::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xf8202328));
    const auto line = [&](const juce::String& text, int x, int y, int size, juce::uint32 colour) {
        g.setColour(juce::Colour(colour));
        g.setFont(juce::Font(juce::FontOptions("Arial", 10, juce::Font::plain).withPointHeight(float(size))));
        g.drawFittedText(text, x, y, 1120 - x, 40, juce::Justification::topLeft, 2, 1);
    };
    const auto folder = processor_.romFolder();
    line("Settings", 80, 50, 24, 0xffffffff);
    line(folder == juce::File() ? "None chosen yet. All 14 files are needed; their names don't matter." : folder.getFullPathName(), 80, 176, 13, 0xffd9dce1);
    line(error_, 80, 204, 13, 0xffffc060);
    line("Power off and on. The memory stays.", 320, 259, 13, 0xffd9dce1);
    line("Back to the factory's memory.", 320, 309, 13, 0xffd9dce1);
    line(processor_.isStandalone() ? "Audio and MIDI devices: the Options button at the top of the window. The memory is saved every minute and on closing."
                                   : "The K2000's memory is saved in the DAW's project.", 80, 360, 13, 0xffd9dce1);
    line("On the panel: a right click presses a button together with its neighbour (arrows, Chan/Bank, plus and minus, soft 1+2, 3+4, 5+6), "
         "or holds a foot switch. The mouse wheel over the display turns the Alpha Wheel.", 80, 390, 13, 0xffd9dce1);
    line("K2000 Reborn " K2_VERSION ", OS " + juce::String(kOsVersion) + ". Copyright (C) 2026 Anthony C. Bartman. Free software under the AGPLv3, without any warranty. "
         "Not affiliated with Kurzweil or Young Chang.", 80, 450, 12, 0xff9aa0aa);
}
