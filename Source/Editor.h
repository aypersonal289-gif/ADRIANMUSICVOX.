#pragma once
#include "Processor.h"

struct NeonLook : juce::LookAndFeel_V4 {
  NeonLook();
  void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
  void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

class AmvPanel;
class AmvEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer {
public:
  explicit AmvEditor(AmvProcessor&);
  ~AmvEditor() override;
  void resized() override;
private:
  NeonLook look;
  std::unique_ptr<AmvPanel> panel;
};
