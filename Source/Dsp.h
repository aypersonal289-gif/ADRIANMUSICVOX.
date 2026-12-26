#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

struct Settings {
  int repeats = 4;                 // 0 = infinito
  double beats = 0.125;
  float fade = 0, pan = 0, swing = 0, human = 0, prob = 1, drywet = 1;
  bool reverse = false, random = false, gate = false, pingpong = false, multi = false;
};

// Envolvente y paneo de la muestra i de una repeticion de longitud len
inline void repGains(int i, int len, int rep, const Settings& s, double sr, float& l, float& r) {
  const int edge = juce::jmax(1, juce::jmin((int)(0.003 * sr), len / 4));
  const int active = s.gate ? juce::jmax(2 * edge, len / 2) : len;
  if (i >= active) { l = r = 0; return; }
  const int in = juce::jmax(edge, (int)(s.fade * 0.5f * (float)active));
  const float env = juce::jmin(1.0f, (float)i / (float)in, (float)(active - 1 - i) / (float)edge);
  const float p = juce::jlimit(-1.0f, 1.0f, s.pan + (s.pingpong ? ((rep & 1) ? -0.8f : 0.8f) : 0.0f));
  l = env * juce::jmin(1.0f, 1.0f - p);
  r = env * juce::jmin(1.0f, 1.0f + p);
}

inline int repLength(int base, int rep, const Settings& s, juce::Random& rnd) {
  double n = base;
  if (s.multi) n /= (double)(1 << juce::jmin(3, (rep - 1) / 2));   // acelera cada 2 repeticiones
  n *= 1.0 + ((rep & 1) ? 0.33 : -0.33) * s.swing;
  n *= 1.0 + (rnd.nextFloat() - 0.5f) * 0.12f * s.human;
  return juce::jlimit(32, base * 2, (int)n);
}

// Stutter en tiempo real: la repeticion 0 es la voz original, que se guarda; luego se repite
class LiveStutter {
public:
  void prepare(double newSr) { sr = newSr; slice.setSize(2, (int)(sr * 8.0) + 16); reset(); }
  void reset() { running = false; }
  void process(juce::AudioBuffer<float>& buf, bool on, const Settings& s, double bpm, double ppq, bool playing) {
    if (!on) { running = false; return; }
    const int base = juce::jlimit(32, slice.getNumSamples() / 2, (int)(sr * 60.0 / bpm * s.beats));
    const int chans = buf.getNumChannels();
    for (int n = 0; n < buf.getNumSamples(); ++n) {
      if (!running) {
        if (playing) {   // entrada cuantizada a la rejilla del DAW
          const double a = ppq + n * bpm / (60.0 * sr);
          if (std::floor(a / s.beats) == std::floor((a - bpm / (60.0 * sr)) / s.beats)) continue;
        }
        startCycle(base, s);
      }
      float g[2] = {1, 1};
      if (rep == 0) {
        for (int c = 0; c < 2; ++c) slice.setSample(c, pos, buf.getSample(juce::jmin(c, chans - 1), n));
      } else if (active) {
        repGains(pos, len, rep, s, sr, g[0], g[1]);
        const int rel = offset + pos;
        const int idx = juce::jlimit(0, captured - 1, s.reverse ? offset + len - 1 - pos : rel);
        for (int c = 0; c < chans; ++c) {
          const float dry = buf.getSample(c, n);
          const float wet = slice.getSample(c, idx) * (chans > 1 ? g[c] : 1.0f * juce::jmax(g[0], g[1])) * gain;
          buf.setSample(c, n, dry + s.drywet * (wet - dry));
        }
      }
      if (++pos >= len) {
        pos = 0; ++rep;
        if (s.repeats > 0 && rep > s.repeats) { startCycle(base, s); continue; }
        len = juce::jmin(captured, repLength(captured, rep, s, rnd));
        offset = (s.random && captured > len) ? rnd.nextInt(captured - len) : 0;
        if (s.random && offset == 0) { len = juce::jmax(32, captured >> rnd.nextInt(3)); offset = rnd.nextInt(captured - len + 1); }
        gain = 1.0f - s.human * 0.3f * rnd.nextFloat();
      }
    }
  }
private:
  void startCycle(int base, const Settings& s) {
    running = true; rep = 0; pos = 0; len = captured = base; offset = 0; gain = 1;
    active = rnd.nextFloat() < s.prob;
  }
  juce::AudioBuffer<float> slice; juce::Random rnd;
  double sr = 44100; bool running = false, active = true;
  int rep = 0, pos = 0, len = 0, captured = 0, offset = 0; float gain = 1;
};

// Stutter fuera de linea de una region (PREVIEW y EXPORT STUTTER suenan igual)
inline juce::AudioBuffer<float> renderStutter(const juce::AudioBuffer<float>& take, int start, int end,
                                              const Settings& s, double bpm, double sr) {
  juce::Random rnd(1234);
  const int region = juce::jmax(32, end - start);
  const int base = juce::jlimit(32, region, (int)(sr * 60.0 / bpm * s.beats));
  const int reps = s.repeats > 0 ? s.repeats : 32;
  juce::AudioBuffer<float> out(2, base * 2 * reps + region);
  out.clear();
  int w = 0;
  for (int rep = 1; rep <= reps; ++rep) {
    int len = juce::jmin(region, repLength(base, rep, s, rnd));
    const int off = (s.random && region > len) ? rnd.nextInt(region - len) : 0;
    for (int i = 0; i < len; ++i) {
      float g[2]; repGains(i, len, rep, s, sr, g[0], g[1]);
      for (int c = 0; c < 2; ++c)
        out.setSample(c, w + i, take.getSample(c, start + off + (s.reverse ? len - 1 - i : i)) * g[c]);
    }
    w += len;
  }
  for (int c = 0; c < 2; ++c) out.copyFrom(c, w, take, c, start, region);  // palabra completa al final
  out.setSize(2, w + region, true);
  return out;
}

struct FxSettings {
  bool chorus = false, phone = false, back = false;
  float cDepth = .5f, cMix = .5f, cRate = 1, cWidth = 1;
  float pTone = .5f, pMix = 1, pFreq = 1200, pRes = .7f, pDrive = .2f;
  float bSize = .6f, bMix = .5f, bDecay = .5f, bPre = 0;   // size y predelay en segundos
  float output = 1;
};

class FxChain {
public:
  static constexpr int maxBlock = 512;
  void prepare(double newSr, const FxSettings& s) {
    sr = newSr;
    juce::dsp::ProcessSpec spec{sr, (juce::uint32)maxBlock, 2};
    loadedSize = -1; updateImpulse(s);
    conv.prepare(spec);
    dryDelay.prepare(spec); dryDelay.setMaximumDelayInSamples((int)(sr * 2.0));
    chorusLine.prepare(spec); chorusLine.setMaximumDelayInSamples((int)(sr * 0.05));
    for (auto* f : {&hp, &lp}) f->prepare(spec);
    hp.setType(juce::dsp::StateVariableTPTFilterType::highpass);
    lp.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
    wet.setSize(2, maxBlock); phase = 0;
  }
  int latency(const FxSettings& s) const { return s.back ? (int)(s.bSize * sr) + (int)(s.bPre * sr) : 0; }

  // Solo desde el hilo de interfaz: ruido con envolvente creciente = reverb invertida
  void updateImpulse(const FxSettings& s) {
    if (std::abs(s.bSize - loadedSize) < 0.005f && std::abs(s.bDecay - loadedDecay) < 0.005f) return;
    loadedSize = s.bSize; loadedDecay = s.bDecay;
    const int n = juce::jmax(64, (int)(s.bSize * sr));
    juce::AudioBuffer<float> ir(2, n);
    juce::Random rnd(77);
    const float k = 8.0f - 6.5f * s.bDecay;
    for (int c = 0; c < 2; ++c)
      for (int i = 0; i < n; ++i) {
        const float t = (float)i / (float)n;
        ir.setSample(c, i, (rnd.nextFloat() * 2 - 1) * std::exp(-k * (1 - t)) * juce::jmin(1.0f, (1 - t) * 50.0f));
      }
    conv.loadImpulseResponse(std::move(ir), sr, juce::dsp::Convolution::Stereo::yes,
                             juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::yes);
  }

  void process(juce::AudioBuffer<float>& b, const FxSettings& s) {
    for (int start = 0; start < b.getNumSamples(); start += maxBlock)
      chunk(b, start, juce::jmin(maxBlock, b.getNumSamples() - start), s);
  }
private:
  void chunk(juce::AudioBuffer<float>& b, int start, int n, const FxSettings& s) {
    const int ch = juce::jmin(2, b.getNumChannels());
    if (s.chorus)
      for (int i = start; i < start + n; ++i) {
        phase += juce::MathConstants<double>::twoPi * s.cRate / sr;
        if (phase > juce::MathConstants<double>::twoPi) phase -= juce::MathConstants<double>::twoPi;
        for (int c = 0; c < ch; ++c) {
          const float x = b.getSample(c, i);
          const float mod = (float)std::sin(phase + c * s.cWidth * juce::MathConstants<double>::halfPi);
          chorusLine.pushSample(c, x);
          const float y = chorusLine.popSample(c, (float)sr * (0.012f + 0.006f * s.cDepth * mod));
          b.setSample(c, i, x + s.cMix * 0.5f * (y - x));
        }
      }
    if (s.phone) {
      const float width = 1.3f + s.pTone * 5.0f;
      hp.setCutoffFrequency(juce::jlimit(20.0f, (float)sr * 0.45f, s.pFreq / width));
      lp.setCutoffFrequency(juce::jlimit(20.0f, (float)sr * 0.45f, s.pFreq * width));
      hp.setResonance(s.pRes); lp.setResonance(s.pRes);
      const float drive = 1.0f + s.pDrive * 8.0f;
      for (int c = 0; c < ch; ++c)
        for (int i = start; i < start + n; ++i) {
          const float x = b.getSample(c, i);
          float y = lp.processSample(c, hp.processSample(c, x));
          y = std::tanh(y * drive) / std::tanh(drive) ;
          b.setSample(c, i, x + s.pMix * (y - x));
        }
    }
    if (s.back) {
      wet.clear();
      for (int c = 0; c < 2; ++c) wet.copyFrom(c, 0, b, juce::jmin(c, ch - 1), start, n);
      juce::dsp::AudioBlock<float> block(wet.getArrayOfWritePointers(), 2, (size_t)n);
      conv.process(juce::dsp::ProcessContextReplacing<float>(block));
      const float delay = (float)latency(s);
      for (int c = 0; c < ch; ++c)
        for (int i = 0; i < n; ++i) {
          dryDelay.pushSample(c, b.getSample(c, start + i));
          b.setSample(c, start + i, dryDelay.popSample(c, delay) + s.bMix * wet.getSample(c, i));
        }
    }
    for (int c = 0; c < ch; ++c)
      for (int i = start; i < start + n; ++i) {   // ganancia + limitador suave
        float y = b.getSample(c, i) * s.output;
        const float a = std::abs(y);
        if (a > 0.9f) y = std::copysign(0.9f + 0.099f * std::tanh((a - 0.9f) / 0.099f), y);
        b.setSample(c, i, y);
      }
  }
  double sr = 44100, phase = 0; float loadedSize = -1, loadedDecay = -1;
  juce::dsp::Convolution conv;
  juce::dsp::DelayLine<float> dryDelay, chorusLine;
  juce::dsp::StateVariableTPTFilter<float> hp, lp;
  juce::AudioBuffer<float> wet;
};
