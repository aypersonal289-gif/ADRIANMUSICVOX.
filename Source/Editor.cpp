#include "Editor.h"
using namespace juce;
namespace { const Colour cyan(0xff2ee6ff), blue(0xff1f8fff), bg(0xff040b18), card(0xff0a1a30); }

NeonLook::NeonLook() {
  setColour(ComboBox::backgroundColourId, card); setColour(ComboBox::outlineColourId, blue);
  setColour(PopupMenu::backgroundColourId, card); setColour(TextButton::textColourOffId, Colours::white);
  setColour(TextButton::textColourOnId, bg); setColour(Label::textColourId, Colours::white);
}
void NeonLook::drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&) {
  const float r = (float)jmin(w, h) * .5f - 6;
  const Point<float> c((float)x + (float)w * .5f, (float)y + (float)h * .5f);
  const float a = a0 + pos * (a1 - a0);
  g.setGradientFill(ColourGradient(Colour(0xff15243c), c.x, c.y - r, Colour(0xff02060d), c.x, c.y + r, false));
  g.fillEllipse(c.x - r + 6, c.y - r + 6, 2 * r - 12, 2 * r - 12);
  Path back, value;
  back.addCentredArc(c.x, c.y, r, r, 0, a0, a1, true);
  value.addCentredArc(c.x, c.y, r, r, 0, a0, a, true);
  g.setColour(Colour(0xff3a5270)); g.strokePath(back, PathStrokeType(4));
  g.setColour(cyan.withAlpha(.25f)); g.strokePath(value, PathStrokeType(11));
  g.setColour(cyan); g.strokePath(value, PathStrokeType(5));
  g.setColour(Colours::white);
  g.drawLine({c.getPointOnCircumference(r * .45f, a), c.getPointOnCircumference(r * .75f, a)}, 4);
}
void NeonLook::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) {
  auto r = b.getLocalBounds().toFloat().reduced(2);
  g.setColour(b.getToggleState() || down ? cyan : (over ? card.brighter(.2f) : card));
  g.fillRoundedRectangle(r, 10);
  g.setColour(blue.withAlpha(.25f)); g.drawRoundedRectangle(r, 10, 4);
  g.setColour(cyan); g.drawRoundedRectangle(r, 10, 1.2f);
}

struct Wave : Component {
  AmvProcessor& p; int anchor = 0;
  explicit Wave(AmvProcessor& pr) : p(pr) {}
  int toSample(float x) const { return (int)(jlimit(0.0f, 1.0f, x / (float)getWidth()) * (float)p.takeLen); }
  float toX(int s) const { return (float)s / (float)jmax(1, p.takeLen.load()) * (float)getWidth(); }
  void paint(Graphics& g) override {
    g.setColour(card); g.fillRoundedRectangle(getLocalBounds().toFloat(), 22);
    g.setColour(cyan); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1), 22, 2);
    const int n = p.takeLen, w = getWidth(); const float mid = (float)getHeight() * .5f;
    if (n == 0) { g.setFont(22); g.drawText(p.recording ? "GRABANDO..." : "Pulsa CAPTURE y reproduce la voz", getLocalBounds(), Justification::centred); return; }
    g.setColour(blue);
    for (int x = 4; x < w - 4; ++x) {
      const int a = toSample((float)x), len = jmin(n - a, jmax(1, n / w));
      if (len <= 0) continue;
      const auto mm = p.take.findMinMax(0, a, len);
      g.drawVerticalLine(x, mid - jmin(1.0f, mm.getEnd()) * mid * .9f, mid - jmax(-1.0f, mm.getStart()) * mid * .9f + 1);
    }
    g.setColour(cyan.withAlpha(.6f));
    for (auto& r : p.words) g.fillRect(toX(r.getStart()), (float)getHeight() - 10, jmax(2.0f, toX(r.getEnd()) - toX(r.getStart()) - 2), 4.0f);
    for (int t : p.transients) g.fillRect(toX(t), 6.0f, 1.5f, 10.0f);
    g.setColour(cyan.withAlpha(.25f));
    g.fillRect(toX(p.selStart), 4.0f, toX(p.selEnd) - toX(p.selStart), (float)getHeight() - 8);
  }
  void mouseDown(const MouseEvent& e) override { anchor = toSample(e.position.x); }
  void mouseDrag(const MouseEvent& e) override {
    if (p.recording || e.getDistanceFromDragStart() < 4) return;
    p.select(anchor, toSample(e.position.x), false); repaint();
  }
  void mouseUp(const MouseEvent& e) override {
    if (p.recording || p.takeLen == 0) return;
    if (e.getDistanceFromDragStart() < 4) {   // clic: palabra detectada o WORD LENGTH desde el punto
      for (auto& r : p.words) if (r.contains(anchor) && !e.mods.isShiftDown()) { p.select(r.getStart(), r.getEnd()); repaint(); return; }
      p.select(anchor, anchor + (int)(p.val("wordms") * .001 * p.sr));
    } else {
      const int a = p.selStart, b = p.selEnd;
      p.select(a, b);
    }
    repaint();
  }
};

class AmvPanel : public Component, private Timer {
public:
  AmvPanel(AmvProcessor& pr, AmvEditor& ed) : p(pr), editor(ed), wave(pr) {
    addAndMakeVisible(wave); wave.setBounds(100, 215, 1105, 250);
    button("CAPTURE", 118, 492, 262, [this] { if (p.recording) p.stopCapture(); else p.startCapture(); });
    button("PLAY WORD", 404, 492, 250, [this] { p.play(false); });
    button("PREVIEW", 672, 492, 246, [this] { p.play(true); });
    drag = button("DRAG TO DAW", 938, 492, 258, [] {});
    drag->addMouseListener(this, false);
    button("AUTO WORDS", 560, 165, 140, [this] { p.analyse(); repaint(); });
    button("UNDO", 710, 165, 80, [this] { p.undoSelect(false); repaint(); });
    button("REDO", 795, 165, 80, [this] { p.undoSelect(true); repaint(); });
    button("CLEAR", 880, 165, 90, [this] { p.clearTake(); repaint(); });
    button("EXPORT AUDIO", 980, 165, 160, [this] { exportMenu(); });
    button("PRESETS", 860, 40, 130, [this] { presetMenu(); });
    button("RESET", 1000, 40, 90, [this] { p.loadFactory(12); });
    toggle("bypass", "BYPASS", 1100, 40, 100);

    combo("repeats", "REPEATS", 130, 670, 170); combo("rate", "RATE", 340, 670, 170);
    knob("fade", "FADE IN", 570, 630, 120); knob("pan", "PAN", 700, 630, 120); knob("output", "OUTPUT", 830, 630, 120);
    knob("drywet", "DRY/WET", 960, 650, 100); knob("gain", "GAIN", 1085, 650, 100);
    const char* t[][2] = {{"stutter", "STUTTER ON"}, {"reverse", "REVERSE"}, {"random", "RANDOM"}, {"gate", "GATE"}, {"pingpong", "PING PONG"}, {"multi", "MULTI"}};
    for (int i = 0; i < 6; ++i) toggle(t[i][0], t[i][1], 100 + i * 123, 775, 120);
    knob("human", "HUMANIZE", 850, 758, 80); knob("swing", "SWING", 940, 758, 80); knob("prob", "PROB", 1030, 758, 80); knob("wordms", "WORD ms", 1120, 758, 80);
    knob("takesec", "TAKE s", 450, 140, 75);

    toggle("chorus", "CHORUS", 120, 885, 130); toggle("phone", "PHONE", 495, 885, 130); toggle("back", "BACKVERB", 860, 885, 150);
    knob("cdepth", "DEPTH", 130, 935, 110); knob("cmix", "MIX", 280, 935, 110); knob("crate", "RATE", 150, 1060, 75); knob("cwidth", "WIDTH", 290, 1060, 75);
    knob("ptone", "TONE", 505, 935, 110); knob("pmix", "MIX", 655, 935, 110); knob("pfreq", "FREQ", 500, 1060, 75); knob("pres", "RESO", 600, 1060, 75); knob("pdrive", "DRIVE", 700, 1060, 75);
    knob("bsize", "SIZE", 885, 935, 110); knob("bmix", "MIX", 1035, 935, 110); knob("bdecay", "DECAY", 900, 1060, 75); knob("bpre", "PRE-DLY", 1040, 1060, 75);
    setSize(1300, 1200);
    startTimerHz(30);
  }
  void paint(Graphics& g) override {
    g.fillAll(bg);
    auto frame = Rectangle<float>(50, 12, 1205, 1176);
    g.setColour(blue.withAlpha(.2f)); g.drawRoundedRectangle(frame, 70, 14);
    g.setColour(cyan); g.drawRoundedRectangle(frame, 70, 2.5f);
    for (int i = 0; i < 3; ++i) g.fillRoundedRectangle(165.0f + (float)i * 18, 60.0f + (float)i * 14, 9, 68.0f - (float)i * 28, 4);
    g.setColour(Colours::white); g.setFont(Font(FontOptions(52, Font::bold))); g.drawText("ADRIANMUSICVOX", 258, 55, 580, 55, Justification::left);
    g.setFont(Font(FontOptions(18)).withExtraKerningFactor(.2f)); g.drawText("VOCAL STUTTERS. FASTER.", 260, 110, 500, 24, Justification::left);
    g.setFont(Font(FontOptions(16)));
    g.drawText("SOURCE", 120, 165, 100, 36, Justification::left);
    const double s = p.sr > 0 ? p.sr : 44100;
    g.drawText(String(p.takeLen / s, 1) + " s TAKE  |  WORD " + String((int)((p.selEnd - p.selStart) * 1000 / s)) + " ms", 210, 165, 240, 36, Justification::centred);
    g.drawText("BPM " + String(p.bpm.load(), 1) + "    " + String(p.sigNum.load()) + "/" + String(p.sigDen.load()), 860, 100, 340, 28, Justification::centred);
    g.setColour(cyan);
    for (int y : {590, 858}) g.fillRect(230, y, 970, 2);
    g.drawText("STUTTER", 120, 578, 110, 28, Justification::left); g.drawText("EFFECTS", 120, 846, 110, 28, Justification::left);
    for (int x : {108, 482, 847}) g.drawRoundedRectangle((float)x, 875, 357, 272, 20, 1.5f);
    meter(g, 68, inL); meter(g, 1227, outL);
    g.setColour(p.clipped ? Colours::red : card.brighter()); g.fillEllipse(1224, 190, 16, 16);
    g.setColour(cyan); g.drawText("v1.0.0      AUDIO MOVES DIFFERENT HERE.", 120, 1155, 1060, 24, Justification::centred);
  }
  void mouseDown(const MouseEvent& e) override {
    if (e.originalComponent == this && Rectangle<int>(1215, 180, 34, 34).contains(e.getPosition())) p.clipped = false;
  }
  void mouseDrag(const MouseEvent& e) override {   // arrastra el stutter procesado como WAV
    if (e.originalComponent != drag || dragging || e.getDistanceFromDragStart() < 8) return;
    auto f = File::getSpecialLocation(File::userMusicDirectory).getChildFile("AdrianMusicVox/stutter_" + String(Time::currentTimeMillis()) + ".wav");
    f.getParentDirectory().createDirectory();
    if (p.exportWav(f, 1, 24, p.sr)) { dragging = true; editor.performExternalDragDropOfFiles({f.getFullPathName()}, false, drag, [this] { dragging = false; }); }
  }
private:
  void meter(Graphics& g, int x, float level) {
    const float h = 700 * jlimit(0.0f, 1.0f, (Decibels::gainToDecibels(level) + 60) / 60);
    g.setColour(card); g.fillRect(x, 215, 10, 700);
    g.setColour(cyan); g.fillRect((float)x, 915 - h, 10.0f, h);
  }
  TextButton* button(const String& name, int x, int y, int w, std::function<void()> fn) {
    auto* b = buttons.add(new TextButton(name));
    b->onClick = std::move(fn); b->setBounds(x, y, w, name == "CAPTURE" || y == 492 ? 66 : 38); addAndMakeVisible(b);
    return b;
  }
  void toggle(const char* id, const String& name, int x, int y, int w) {
    auto* b = button(name, x, y, w, [] {});
    b->setClickingTogglesState(true);
    ba.add(new AudioProcessorValueTreeState::ButtonAttachment(p.apvts, id, *b));
  }
  void label(const String& name, int x, int y, int w) {
    auto* l = labels.add(new Label({}, name));
    l->setJustificationType(Justification::centred); l->setBounds(x, y, w, 20); addAndMakeVisible(l);
  }
  void knob(const char* id, const String& name, int x, int y, int size) {
    auto* s = sliders.add(new Slider(Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox));
    s->setPopupDisplayEnabled(true, true, this); s->setBounds(x, y + 16, size, size); addAndMakeVisible(s);
    sa.add(new AudioProcessorValueTreeState::SliderAttachment(p.apvts, id, *s));
    s->setDoubleClickReturnValue(true, p.apvts.getParameter(id)->convertFrom0to1(p.apvts.getParameter(id)->getDefaultValue()));
    label(name, x - 10, y, size + 20);
  }
  void combo(const char* id, const String& name, int x, int y, int w) {
    auto* c = combos.add(new ComboBox());
    c->addItemList(p.apvts.getParameter(id)->getAllValueStrings(), 1); c->setBounds(x, y, w, 56); addAndMakeVisible(c);
    ca.add(new AudioProcessorValueTreeState::ComboBoxAttachment(p.apvts, id, *c));
    label(name, x, y - 35, w);
  }
  void exportMenu() {
    PopupMenu m;
    const char* kinds[] = {"EXPORT WORD", "EXPORT STUTTER", "EXPORT FULL TAKE", "EXPORT PROCESSED AUDIO"};
    const int bits[] = {16, 24, 32}; const int rates[] = {44100, 48000, 96000};
    for (int k = 0; k < 4; ++k) {
      PopupMenu sub;
      for (int b = 0; b < 3; ++b) for (int r = 0; r < 3; ++r)
        sub.addItem(String(bits[b]) + (b == 2 ? " bit float / " : " bit / ") + String(rates[r]) + " Hz",
                    [this, k, bit = bits[b], rate = rates[r]] {
          chooser = std::make_unique<FileChooser>("Guardar WAV", File::getSpecialLocation(File::userMusicDirectory).getChildFile("AdrianMusicVox.wav"), "*.wav");
          chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this, k, bit, rate](const FileChooser& fc) {
            const auto f = fc.getResult();
            if (f != File() && !p.exportWav(f.withFileExtension("wav"), k, bit, rate))
              AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "Exportar", "No hay audio o no se pudo guardar.");
          });
        });
      m.addSubMenu(kinds[k], sub);
    }
    m.showMenuAsync({});
  }
  void presetMenu() {
    PopupMenu m, fac, user, del;
    const auto names = AmvProcessor::factoryNames();
    for (int i = 0; i < names.size(); ++i) fac.addItem(names[i], [this, i] { p.loadFactory(i); });
    for (auto& f : AmvProcessor::presetDir().findChildFiles(File::findFiles, false, "*.amvpreset")) {
      user.addItem(f.getFileNameWithoutExtension(), [this, f] { p.loadPreset(f); });
      del.addItem(f.getFileNameWithoutExtension(), [f] { f.moveToTrash(); });
    }
    m.addSubMenu("FACTORY PRESETS", fac); m.addSubMenu("USER PRESETS", user);
    m.addItem("SAVE PRESET...", [this] {
      chooser = std::make_unique<FileChooser>("Guardar preset", AmvProcessor::presetDir().getChildFile("Mi preset.amvpreset"), "*.amvpreset");
      chooser->launchAsync(FileBrowserComponent::saveMode, [this](const FileChooser& fc) {
        if (fc.getResult() != File()) p.savePreset(fc.getResult().getFileNameWithoutExtension()); });
    });
    m.addItem("LOAD PRESET...", [this] {
      chooser = std::make_unique<FileChooser>("Cargar preset", AmvProcessor::presetDir(), "*.amvpreset");
      chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this](const FileChooser& fc) {
        p.loadPreset(fc.getResult()); });
    });
    m.addSubMenu("DELETE PRESET", del);
    m.showMenuAsync({});
  }
  void timerCallback() override {
    inL = jmax(p.inPeak.load(), inL * .85f); outL = jmax(p.outPeak.load(), outL * .85f);
    buttons[0]->setButtonText(p.recording ? "STOP" : "CAPTURE");
    buttons[0]->setToggleState(p.recording, dontSendNotification);
    repaint();
  }
  AmvProcessor& p; AmvEditor& editor; Wave wave;
  float inL = 0, outL = 0; bool dragging = false; TextButton* drag = nullptr;
  OwnedArray<TextButton> buttons; OwnedArray<Slider> sliders; OwnedArray<ComboBox> combos; OwnedArray<Label> labels;
  OwnedArray<AudioProcessorValueTreeState::SliderAttachment> sa;
  OwnedArray<AudioProcessorValueTreeState::ButtonAttachment> ba;
  OwnedArray<AudioProcessorValueTreeState::ComboBoxAttachment> ca;
  std::unique_ptr<FileChooser> chooser;
};

AmvEditor::AmvEditor(AmvProcessor& p) : AudioProcessorEditor(p) {
  setLookAndFeel(&look);
  panel = std::make_unique<AmvPanel>(p, *this);
  addAndMakeVisible(*panel);
  setResizable(true, true);
  getConstrainer()->setFixedAspectRatio(1300.0 / 1200.0);
  setResizeLimits(650, 600, 1950, 1800);
  setSize(845, 780);
}
AmvEditor::~AmvEditor() { setLookAndFeel(nullptr); }
void AmvEditor::resized() { panel->setTransform(AffineTransform::scale((float)getWidth() / 1300.0f)); }
AudioProcessorEditor* AmvProcessor::createEditor() { return new AmvEditor(*this); }
