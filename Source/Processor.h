#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Dsp.h"

class AmvProcessor : public juce::AudioProcessor, private juce::Timer {
public:
  AmvProcessor();
  ~AmvProcessor() override { stopTimer(); }
  void prepareToPlay(double, int) override;
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout&) const override;
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }
  const juce::String getName() const override { return "AdrianMusicVox"; }
  bool acceptsMidi() const override { return false; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 2.0; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}
  void getStateInformation(juce::MemoryBlock&) override;
  void setStateInformation(const void*, int) override;

  float val(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
  Settings stutterSettings() const;
  FxSettings fxSettings() const;

  // captura y seleccion (interfaz)
  void startCapture() { if (sr > 0) { playing = false; takeLen = 0; selStart = selEnd = 0; words.clear(); transients.clear(); undo.clear(); redo.clear(); recording = true; } }
  void stopCapture();
  void clearTake() { recording = false; playing = false; takeLen = 0; words.clear(); transients.clear(); selStart = selEnd = 0; undo.clear(); redo.clear(); }
  void select(int a, int b, bool remember = true);
  void undoSelect(bool forward);
  void analyse();
  void play(bool stuttered);
  juce::AudioBuffer<float> render(int kind);   // 0 palabra, 1 stutter, 2 toma, 3 procesado
  bool exportWav(const juce::File&, int kind, int bits, double rate);

  static juce::StringArray factoryNames();
  void loadFactory(int);
  static juce::File presetDir();
  bool savePreset(const juce::String&);
  bool loadPreset(const juce::File&);

  juce::AudioProcessorValueTreeState apvts;
  juce::AudioBuffer<float> take;
  std::atomic<int> takeLen{0}, selStart{0}, selEnd{0};
  std::atomic<bool> recording{false}, playing{false}, clipped{false};
  std::atomic<float> inPeak{0}, outPeak{0};
  std::atomic<double> bpm{120.0};
  std::atomic<int> sigNum{4}, sigDen{4};
  std::vector<juce::Range<int>> words;
  std::vector<int> transients;
  double sr = 0;
private:
  static juce::AudioProcessorValueTreeState::ParameterLayout layout();
  void timerCallback() override;
  LiveStutter live; FxChain fx;
  juce::SpinLock lock;
  juce::AudioBuffer<float> preview; int previewPos = 0;
  std::vector<juce::Range<int>> undo, redo;
};
