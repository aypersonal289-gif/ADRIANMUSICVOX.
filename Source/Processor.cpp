#include "Processor.h"
using namespace juce;

AudioProcessorValueTreeState::ParameterLayout AmvProcessor::layout() {
  AudioProcessorValueTreeState::ParameterLayout l;
  auto f = [&](const char* id, const char* name, float lo, float hi, float def) {
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{id, 1}, name, NormalisableRange<float>(lo, hi), def)); };
  auto b = [&](const char* id, const char* name) { l.add(std::make_unique<AudioParameterBool>(ParameterID{id, 1}, name, false)); };
  l.add(std::make_unique<AudioParameterChoice>(ParameterID{"repeats", 1}, "Repeats",
        StringArray{"1", "2", "3", "4", "6", "8", "12", "16", "INF"}, 3));
  l.add(std::make_unique<AudioParameterChoice>(ParameterID{"rate", 1}, "Rate",
        StringArray{"1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/4T", "1/8T", "1/16T", "1/32T"}, 4));
  b("stutter", "Stutter"); b("reverse", "Reverse"); b("random", "Random"); b("gate", "Gate");
  b("pingpong", "Ping Pong"); b("multi", "Multi Repeat"); b("bypass", "Bypass");
  f("fade", "Fade In", 0, 1, 0); f("pan", "Pan", -1, 1, 0); f("output", "Output dB", -60, 12, 0);
  f("gain", "Input Gain dB", -24, 24, 0); f("drywet", "Dry/Wet", 0, 1, 1);
  f("human", "Humanize", 0, 1, 0); f("swing", "Swing", 0, 1, 0); f("prob", "Probability", 0, 1, 1);
  f("wordms", "Word Length ms", 30, 2000, 300); f("takesec", "Take Length s", 1, 30, 12);
  b("chorus", "Chorus"); f("cdepth", "Chorus Depth", 0, 1, .5f); f("cmix", "Chorus Mix", 0, 1, .5f);
  f("crate", "Chorus Rate Hz", .05f, 8, 1); f("cwidth", "Chorus Width", 0, 1, 1);
  b("phone", "Phone"); f("ptone", "Phone Tone", 0, 1, .4f); f("pmix", "Phone Mix", 0, 1, 1);
  f("pfreq", "Phone Frequency", 400, 3500, 1200); f("pres", "Phone Resonance", .5f, 4, .7f); f("pdrive", "Phone Drive", 0, 1, .2f);
  b("back", "Backverb"); f("bsize", "Backverb Size s", .1f, 1.5f, .6f); f("bmix", "Backverb Mix", 0, 1, .5f);
  f("bdecay", "Backverb Decay", 0, 1, .5f); f("bpre", "Backverb PreDelay ms", 0, 200, 0);
  return l;
}

AmvProcessor::AmvProcessor()
  : AudioProcessor(BusesProperties().withInput("In", AudioChannelSet::stereo(), true)
                                    .withOutput("Out", AudioChannelSet::stereo(), true)),
    apvts(*this, nullptr, "AMV", layout()) { startTimerHz(10); }

Settings AmvProcessor::stutterSettings() const {
  static const int reps[] = {1, 2, 3, 4, 6, 8, 12, 16, 0};
  static const double beats[] = {2, 1, .5, .25, .125, .0625, 2.0 / 3, 1.0 / 3, 1.0 / 6, 1.0 / 12};
  Settings s;
  s.repeats = reps[(int)val("repeats")]; s.beats = beats[(int)val("rate")];
  s.fade = val("fade"); s.pan = val("pan"); s.swing = val("swing"); s.human = val("human");
  s.prob = val("prob"); s.drywet = val("drywet");
  s.reverse = val("reverse") > .5f; s.random = val("random") > .5f; s.gate = val("gate") > .5f;
  s.pingpong = val("pingpong") > .5f; s.multi = val("multi") > .5f;
  return s;
}

FxSettings AmvProcessor::fxSettings() const {
  FxSettings s;
  s.chorus = val("chorus") > .5f; s.cDepth = val("cdepth"); s.cMix = val("cmix"); s.cRate = val("crate"); s.cWidth = val("cwidth");
  s.phone = val("phone") > .5f; s.pTone = val("ptone"); s.pMix = val("pmix"); s.pFreq = val("pfreq"); s.pRes = val("pres"); s.pDrive = val("pdrive");
  s.back = val("back") > .5f; s.bSize = val("bsize"); s.bMix = val("bmix"); s.bDecay = val("bdecay"); s.bPre = val("bpre") * .001f;
  s.output = Decibels::decibelsToGain(val("output"), -60.0f);
  return s;
}

void AmvProcessor::prepareToPlay(double rate, int) {
  const SpinLock::ScopedLockType g(lock);
  recording = false; playing = false;
  if (rate != sr) {   // conserva la toma si cambia la frecuencia
    AudioBuffer<float> next(2, (int)(rate * 30));
    next.clear();
    int n = 0;
    if (sr > 0 && takeLen > 0) {
      const double ratio = sr / rate;
      n = jmin(next.getNumSamples(), (int)(takeLen / ratio));
      for (int c = 0; c < 2; ++c) { LagrangeInterpolator it; it.process(ratio, take.getReadPointer(c), next.getWritePointer(c), n, takeLen, 0); }
      selStart = (int)(selStart / ratio); selEnd = jmin(n, (int)(selEnd / ratio));
    }
    take = std::move(next); takeLen = n; sr = rate; undo.clear(); redo.clear(); analyse();
  }
  live.prepare(rate);
  fx.prepare(rate, fxSettings());
  setLatencySamples(fx.latency(fxSettings()));
}

bool AmvProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
  const auto out = l.getMainOutputChannelSet();
  return out == l.getMainInputChannelSet() && (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo());
}

void AmvProcessor::processBlock(AudioBuffer<float>& b, MidiBuffer&) {
  ScopedNoDenormals nd;
  const int n = b.getNumSamples(), ch = b.getNumChannels();
  if (n == 0 || ch == 0) return;
  double ppq = 0; bool rolling = false;
  if (auto* ph = getPlayHead())
    if (auto p = ph->getPosition()) {
      if (auto t = p->getBpm(); t && *t > 20) bpm = *t;
      if (auto q = p->getPpqPosition()) { ppq = *q; rolling = p->getIsPlaying(); }
      if (auto ts = p->getTimeSignature()) { sigNum = ts->numerator; sigDen = ts->denominator; }
    }
  const bool bypass = val("bypass") > .5f;
  if (!bypass) b.applyGain(Decibels::decibelsToGain(val("gain")));
  inPeak = b.getMagnitude(0, n);

  const SpinLock::ScopedTryLockType g(lock);
  if (g.isLocked() && recording) {
    const int have = takeLen, max = jmin(take.getNumSamples(), (int)(val("takesec") * sr));
    const int count = jmax(0, jmin(n, max - have));
    for (int c = 0; c < 2; ++c) take.copyFrom(c, have, b, jmin(c, ch - 1), 0, count);
    takeLen = have + count;
    if (have + count >= max) recording = false;   // el analisis lo hace el temporizador
  }
  if (!bypass) live.process(b, val("stutter") > .5f, stutterSettings(), bpm, ppq, rolling);
  else live.reset();
  if (g.isLocked() && playing) {
    const int count = jmax(0, jmin(n, preview.getNumSamples() - previewPos));
    b.clear();
    for (int c = 0; c < ch; ++c) b.copyFrom(c, 0, preview, c, previewPos, count);
    previewPos += count;
    if (previewPos >= preview.getNumSamples()) playing = false;
  }
  auto s = fxSettings();
  if (bypass) { s.chorus = s.phone = false; s.bMix = 0; s.output = 1; }  // bypass mantiene la latencia
  fx.process(b, s);
  const float peak = b.getMagnitude(0, n);
  outPeak = peak;
  if (peak > 0.9f) clipped = true;
}

void AmvProcessor::timerCallback() {
  if (sr <= 0) return;
  const auto s = fxSettings();
  fx.updateImpulse(s);
  if (fx.latency(s) != getLatencySamples()) setLatencySamples(fx.latency(s));
  if (!recording && takeLen > 0 && selEnd == 0) stopCapture();
}

void AmvProcessor::stopCapture() {
  recording = false;
  analyse();
  if (!words.empty()) select(words[0].getStart(), words[0].getEnd(), false);
  else select(0, jmin((int)takeLen, (int)(val("wordms") * .001 * sr)), false);
}

// Palabras = regiones separadas por silencio. Transitorios = saltos de energia (independientes)
void AmvProcessor::analyse() {
  words.clear(); transients.clear();
  const int n = takeLen, hop = jmax(1, (int)(sr * .01));
  if (n < hop) return;
  std::vector<float> e;
  float top = 0;
  for (int i = 0; i + hop <= n; i += hop) {
    e.push_back((take.getRMSLevel(0, i, hop) + take.getRMSLevel(1, i, hop)) * .5f);
    top = jmax(top, e.back());
  }
  const float open = jmax(.004f, top * .12f), close = open * .5f;
  int start = -1, quiet = 0;
  float prev = 0;
  for (int k = 0; k < (int)e.size(); ++k) {
    if (e[(size_t)k] > open && e[(size_t)k] > prev * 1.8f) transients.push_back(k * hop);
    prev = e[(size_t)k];
    if (start < 0) { if (e[(size_t)k] > open) { start = k; quiet = 0; } }
    else if (e[(size_t)k] < close) { if (++quiet >= 8) { words.push_back({start * hop, (k - quiet + 1) * hop}); start = -1; } }
    else quiet = 0;
  }
  if (start >= 0) words.push_back({start * hop, n});
}

void AmvProcessor::select(int a, int b, bool remember) {
  const int n = takeLen;
  a = jlimit(0, n, a); b = jlimit(0, n, b);
  if (b < a) std::swap(a, b);
  if (remember && selEnd > 0) { undo.push_back({selStart.load(), selEnd.load()}); redo.clear(); }
  selStart = a; selEnd = b;
}

void AmvProcessor::undoSelect(bool forward) {
  auto& from = forward ? redo : undo; auto& to = forward ? undo : redo;
  if (from.empty()) return;
  to.push_back({selStart.load(), selEnd.load()});
  selStart = from.back().getStart(); selEnd = from.back().getEnd(); from.pop_back();
}

AudioBuffer<float> AmvProcessor::render(int kind) {
  const int n = takeLen;
  const int a = kind >= 2 ? 0 : selStart.load(), b = kind >= 2 ? n : selEnd.load();
  if (recording || b - a < 32) return {};
  if (kind == 1) return renderStutter(take, a, b, stutterSettings(), bpm, sr);
  AudioBuffer<float> out(2, b - a);
  for (int c = 0; c < 2; ++c) out.copyFrom(c, 0, take, c, a, b - a);
  return out;
}

void AmvProcessor::play(bool stuttered) {
  auto next = render(stuttered ? 1 : 0);
  if (next.getNumSamples() == 0) return;
  const SpinLock::ScopedLockType g(lock);
  preview = std::move(next); previewPos = 0; playing = true;
}

bool AmvProcessor::exportWav(const File& file, int kind, int bits, double rate) {
  auto audio = render(kind);
  if (audio.getNumSamples() == 0) return false;
  if (kind == 1 || kind == 3) {   // efectos en una cadena aparte, sin tocar la de tiempo real
    auto s = fxSettings();
    FxChain off; off.prepare(sr, s);
    const int lat = off.latency(s), len = audio.getNumSamples() + lat + (int)(sr * .05);
    audio.setSize(2, len, true, true);
    off.process(audio, s);
    AudioBuffer<float> t(2, len - (s.back ? (int)(s.bPre * sr) : 0));
    for (int c = 0; c < 2; ++c) t.copyFrom(c, 0, audio, c, len - t.getNumSamples(), t.getNumSamples());
    audio = std::move(t);
  }
  if (std::abs(rate - sr) > 1) {
    const double ratio = sr / rate;
    const int inN = audio.getNumSamples(), outN = (int)(inN / ratio);
    AudioBuffer<float> r(2, outN);
    for (int c = 0; c < 2; ++c) { WindowedSincInterpolator it; it.process(ratio, audio.getReadPointer(c), r.getWritePointer(c), outN, inN, 0); }
    audio = std::move(r);
  }
  file.deleteFile();
  std::unique_ptr<FileOutputStream> os(file.createOutputStream());
  if (os == nullptr) return false;
  WavAudioFormat wav;
  std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(), rate, 2, bits, {}, 0));
  if (w == nullptr) return false;
  os.release();
  return w->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}

StringArray AmvProcessor::factoryNames() {
  return {"Vocal Glitch", "Rapid Stutter", "Hyper Vocal", "Trap Chops", "Drill Vocal", "R&B Vocal", "Future Voice",
          "Reverse Vocal", "Radio Voice", "Cyber Voice", "Rhythmic Chops", "Experimental FX", "Clean Vocal",
          "Extreme Stutter", "Adrian Signature"};
}

void AmvProcessor::loadFactory(int i) {
  static const char* data[] = {
    "rate=4 repeats=4 random=1 human=.3", "rate=5 repeats=7", "rate=4 repeats=5 chorus=1 cmix=.7 multi=1",
    "rate=3 repeats=2 gate=1 swing=.3", "rate=8 repeats=3 swing=.5 pingpong=1", "rate=2 repeats=1 chorus=1 cmix=.35 drywet=.7",
    "rate=4 repeats=3 chorus=1 cdepth=.8 back=1 bmix=.35", "rate=2 repeats=1 reverse=1 back=1 bmix=.5",
    "phone=1 ptone=.3 pdrive=.5", "phone=1 pfreq=2000 pres=2 chorus=1 crate=4", "rate=7 repeats=4 gate=1",
    "rate=4 repeats=8 random=1 reverse=1 multi=1 pingpong=1 prob=.7", "rate=2 repeats=0",
    "rate=5 repeats=8 multi=1 gate=1", "rate=4 repeats=3 fade=.2 pingpong=1 chorus=1 cmix=.3 back=1 bmix=.3"};
  if (i < 0 || i >= 15) return;
  // restablece el sonido; conserva activacion, niveles y ajustes de captura
  const StringArray keep{"stutter", "bypass", "gain", "output", "wordms", "takesec"};
  for (auto* p : getParameters())
    if (auto* r = dynamic_cast<RangedAudioParameter*>(p))
      if (!keep.contains(r->paramID)) r->setValueNotifyingHost(r->getDefaultValue());
  for (auto& t : StringArray::fromTokens(data[i], " ", ""))
    if (auto* r = apvts.getParameter(t.upToFirstOccurrenceOf("=", false, false)))
      r->setValueNotifyingHost(r->convertTo0to1(t.fromFirstOccurrenceOf("=", false, false).getFloatValue()));
}

File AmvProcessor::presetDir() {
  auto d = File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("AdrianMusicVox/Presets");
  d.createDirectory();
  return d;
}
bool AmvProcessor::savePreset(const String& name) {
  auto xml = apvts.copyState().createXml();
  const auto safe = File::createLegalFileName(name.trim());
  return safe.isNotEmpty() && xml != nullptr && xml->writeTo(presetDir().getChildFile(safe + ".amvpreset"));
}
bool AmvProcessor::loadPreset(const File& f) {
  auto xml = parseXML(f);
  if (xml == nullptr || !xml->hasTagName("AMV")) return false;
  apvts.replaceState(ValueTree::fromXml(*xml));
  return true;
}

// El proyecto del DAW guarda parametros, seleccion y la toma (FLAC 24 bits)
void AmvProcessor::getStateInformation(MemoryBlock& dest) {
  auto state = apvts.copyState();
  if (takeLen > 0 && !recording) {
    MemoryBlock data;
    {
      FlacAudioFormat flac;
      auto* os = new MemoryOutputStream(data, false);
      std::unique_ptr<AudioFormatWriter> w(flac.createWriterFor(os, sr, 2, 24, {}, 0));
      if (w != nullptr) w->writeFromAudioSampleBuffer(take, 0, takeLen); else delete os;
    }
    state.setProperty("take", data.toBase64Encoding(), nullptr);
    state.setProperty("selA", selStart.load(), nullptr);
    state.setProperty("selB", selEnd.load(), nullptr);
  }
  if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void AmvProcessor::setStateInformation(const void* d, int size) {
  auto xml = getXmlFromBinary(d, size);
  if (xml == nullptr || !xml->hasTagName("AMV")) return;
  auto state = ValueTree::fromXml(*xml);
  const String saved = state.getProperty("take").toString();
  const int a = state.getProperty("selA", 0), b = state.getProperty("selB", 0);
  state.removeProperty("take", nullptr);
  apvts.replaceState(state);
  MemoryBlock data;
  if (saved.isEmpty() || !data.fromBase64Encoding(saved)) return;
  FlacAudioFormat flac;
  std::unique_ptr<AudioFormatReader> r(flac.createReaderFor(new MemoryInputStream(data, false), true));
  if (r == nullptr) return;
  {
    const SpinLock::ScopedLockType g(lock);
    if (sr <= 0) { sr = r->sampleRate; take.setSize(2, (int)(sr * 30)); take.clear(); }
    const int inN = (int)r->lengthInSamples;
    AudioBuffer<float> in(2, inN);
    r->read(&in, 0, inN, 0, true, true);
    const double ratio = r->sampleRate / sr;
    const int n = jmin(take.getNumSamples(), (int)(inN / ratio));
    for (int c = 0; c < 2; ++c) { LagrangeInterpolator it; it.process(ratio, in.getReadPointer(c), take.getWritePointer(c), n, inN, 0); }
    takeLen = n; playing = false; selStart = jlimit(0, n, (int)(a / ratio)); selEnd = jlimit(0, n, (int)(b / ratio));
  }
  analyse();
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AmvProcessor(); }
