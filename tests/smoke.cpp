#include "Editor.h"
#include <iostream>
static int fails = 0;
static void check(bool ok, const char* what) { std::cout << (ok ? "OK    " : "FALLO ") << what << "\n"; fails += !ok; }

int main() {
  juce::ScopedJuceInitialiser_GUI gui;
  for (double sr : {44100.0, 48000.0, 88200.0, 96000.0}) {
    AmvProcessor p; p.setPlayConfigDetails(2, 2, sr, 1024); p.prepareToPlay(sr, 1024);
    juce::MidiBuffer m; juce::AudioBuffer<float> b(2, 1024); long t = 0;
    auto run = [&](int blocks) {   // dos "palabras" separadas por silencio
      float diff = 0; bool finite = true;
      for (int k = 0; k < blocks; ++k) {
        for (int i = 0; i < 1024; ++i, ++t) {
          const double s = std::fmod((double)t / sr, 1.0);
          const float v = s < .4 ? (float)(0.5 * std::sin(6.2831853 * (200 + 300 * s) * s)) : 0.0f;
          b.setSample(0, i, v); b.setSample(1, i, v);
        }
        juce::AudioBuffer<float> in; in.makeCopyOf(b);
        p.processBlock(b, m);
        for (int i = 0; i < 1024; ++i) { finite &= std::isfinite(b.getSample(0, i)) && std::abs(b.getSample(0, i)) <= 1.0f; diff += std::abs(b.getSample(0, i) - in.getSample(0, i)); }
      }
      return finite ? diff : -1.0f;
    };
    std::cout << "--- " << sr << " Hz\n";
    check(run(20) == 0.0f, "sin efectos la senal pasa intacta");
    p.startCapture(); run((int)(sr * 3 / 1024)); p.stopCapture();
    check(p.takeLen > sr * 2 && p.words.size() >= 2, "captura y deteccion de palabras");
    for (const char* id : {"stutter", "chorus", "phone", "back"}) {
      p.apvts.getParameter(id)->setValueNotifyingHost(1);
      juce::Thread::sleep(150);
      check(run(120) > 1.0f, id);
      p.apvts.getParameter(id)->setValueNotifyingHost(0);
    }
    for (int i = 0; i < 15; ++i) { p.loadFactory(i); if (run(8) < 0) check(false, "preset inestable"); }
    p.loadFactory(14);
    auto f = juce::File::createTempFile(".wav");
    for (int kind = 0; kind < 4; ++kind) check(p.exportWav(f, kind, 24, 48000) && f.getSize() > 1000, "exportacion WAV");
    f.deleteFile();
    juce::MemoryBlock state; p.getStateInformation(state);
    AmvProcessor q; q.prepareToPlay(sr, 512); q.setStateInformation(state.getData(), (int)state.getSize());
    check(q.takeLen == p.takeLen && q.selEnd == p.selEnd, "guardar y restaurar sesion");
    if (sr == 48000.0) {
      std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
      e->setSize(1300, 1200);
      juce::File out("/tmp/ui.png"); out.deleteFile(); juce::FileOutputStream os(out);
      juce::PNGImageFormat().writeImageToStream(e->createComponentSnapshot(e->getLocalBounds()), os);
    }
  }
  std::cout << "fallos: " << fails << "\n";
  return fails;
}
