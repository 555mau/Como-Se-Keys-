#include "Plugin.h"
#include "BinaryData.h"

namespace {
constexpr int W = 1420, H = 1026;   // design size = the artwork's pixels
const juce::Colour red(0xffff2a2a), silver(0xffd6d2cf);
using G = juce::Graphics;
using R = juce::Rectangle<float>;

enum class Fx { keys, layers, gear, info, arrow, social };

// Transparent overlay that draws every animation; never takes the mouse.
struct FxLayer : juce::Component {
    struct Burst { Fx kind; juce::Point<float> at; float t; };
    struct Ember { juce::Point<float> at, vel; float life; };
    std::vector<Burst> bursts;
    std::vector<Ember> embers;
    juce::Random rng;
    bool wasBusy = false;

    FxLayer() { setInterceptsMouseClicks(false, false); }
    void burst(Fx kind, juce::Point<float> at) { bursts.push_back({ kind, at, 0.0f }); spray(at, 16, 9.0f); }
    void spray(juce::Point<float> at, int count, float speed) {
        for (int i = 0; i < count && embers.size() < 300; ++i) {
            const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi, s = speed * (0.3f + rng.nextFloat());
            embers.push_back({ at, { std::cos(a) * s, std::sin(a) * s - speed * 0.4f }, 1.0f });
        }
    }
    void tick() {
        for (auto& b : bursts) b.t += 0.045f;
        for (auto& e : embers) { e.at += e.vel; e.vel.y += 0.35f; e.vel *= 0.95f; e.life -= 0.04f; }
        bursts.erase(std::remove_if(bursts.begin(), bursts.end(), [](auto& b) { return b.t >= 1.0f; }), bursts.end());
        embers.erase(std::remove_if(embers.begin(), embers.end(), [](auto& e) { return e.life <= 0.0f; }), embers.end());
        const bool busy = ! bursts.empty() || ! embers.empty();
        if (busy || wasBusy) repaint();
        wasBusy = busy;
    }
    void paint(G& g) override {
        for (auto& e : embers) {
            g.setColour(red.withAlpha(e.life * 0.35f));
            g.fillEllipse(R(12, 12).withCentre(e.at));
            g.setColour(juce::Colour(0xffffb0a0).withAlpha(e.life));
            g.drawLine({ e.at - e.vel, e.at }, 2.5f);
        }
        for (auto& b : bursts) {
            const float t = b.t, a = 1.0f - t, ease = 1.0f - a * a * a;
            auto ring = [&](float radius, float thick) {
                g.setColour(red.withAlpha(a));
                g.drawEllipse(R(radius * 2, radius * 2).withCentre(b.at), thick);
            };
            ring(30 + 80 * ease, 4.0f * a + 0.5f);
            if (b.kind == Fx::keys) {               // music notes float away
                for (int i = 0; i < 4; ++i) {
                    const auto c = b.at.translated((i - 1.5f) * 50.0f * ease + 10 * std::sin(t * 9 + i), -140 * ease - i * 8.0f);
                    g.setColour(silver.withAlpha(a));
                    g.fillEllipse(c.x, c.y, 15, 11);
                    g.drawLine(c.x + 14, c.y + 5, c.x + 14, c.y - 30, 3);
                    g.drawLine(c.x + 14, c.y - 30, c.x + 26, c.y - 20, 4);
                }
            } else if (b.kind == Fx::layers) {      // stacked plates rise
                for (int i = 0; i < 4; ++i) {
                    g.setColour(red.withAlpha(a * (1.0f - i * 0.2f)));
                    g.drawRoundedRectangle(R(90, 22).withCentre(b.at.translated(0, -(30.0f + i * 26) * ease)), 6, 3);
                }
            } else if (b.kind == Fx::gear) {        // spinning cog teeth
                for (int i = 0; i < 10; ++i) {
                    const float an = i * 0.628f + t * 5.0f, r1 = 45 + 30 * ease;
                    g.setColour(silver.withAlpha(a));
                    g.drawLine({ b.at.getPointOnCircumference(r1, an), b.at.getPointOnCircumference(r1 + 20, an) }, 8);
                }
            } else if (b.kind == Fx::info) {        // scan line over the whole panel
                const float y = (float) H * ease;
                g.setGradientFill(juce::ColourGradient(red.withAlpha(0.0f), 0, y - 90, red.withAlpha(0.35f * a), 0, y, false));
                g.fillRect(0.0f, y - 90, (float) W, 90.0f);
            } else if (b.kind == Fx::arrow) {       // glint sweeps the meter and the title
                for (auto area : { R(529, 150, 496, 245), R(605, 25, 500, 50) }) {
                    const float x = area.getX() + (area.getWidth() - 60) * ease;
                    g.setColour(juce::Colours::white.withAlpha(0.45f * a));
                    g.fillRect(R(x, area.getY(), 60, area.getHeight()));
                }
            } else if (b.kind == Fx::social) {      // hearts
                for (int i = 0; i < 6; ++i) {
                    const auto c = b.at.translated((i - 2.5f) * 34.0f * ease, 30 + 110 * ease + 12 * std::sin(i * 2.1f));
                    juce::Path h;
                    h.startNewSubPath(0, 6);
                    h.cubicTo(-14, -8, -2, -16, 0, -5);
                    h.cubicTo(2, -16, 14, -8, 0, 6);
                    g.setColour(red.withAlpha(a));
                    g.fillPath(h, juce::AffineTransform::scale(1.3f).translated(c.x, c.y));
                }
            }
        }
    }
};

struct HotButton : juce::Button {
    juce::String text;   // non-empty = Instagram pill
    HotButton(const juce::String& tip, const juce::String& label = {}) : juce::Button(tip), text(label) {
        setTooltip(tip);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paintButton(G& g, bool over, bool down) override {
        auto b = getLocalBounds().toFloat().reduced(2);
        if (down) b = b.reduced(3);
        if (text.isNotEmpty()) {
            g.setColour(juce::Colour(down ? 0xff6a1010 : 0xe0140c0c));
            g.fillRoundedRectangle(b, 7);
            g.setColour(over ? red : red.withAlpha(0.45f));
            g.drawRoundedRectangle(b, 7, over ? 2.0f : 1.2f);
            const R icon(b.getX() + 8, b.getCentreY() - 8, 16, 16);
            g.setColour(juce::Colours::white);
            g.drawRoundedRectangle(icon, 4.5f, 1.6f);
            g.drawEllipse(icon.reduced(4.3f), 1.6f);
            g.fillEllipse(icon.getRight() - 4.5f, icon.getY() + 2.5f, 2.2f, 2.2f);
            g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
            g.drawText(text, b.withTrimmedLeft(30), juce::Justification::centredLeft);
            return;
        }
        if (getToggleState()) { g.setColour(red.withAlpha(0.28f)); g.fillRoundedRectangle(b, 6);
                                g.setColour(red); g.drawRoundedRectangle(b, 6, 2.5f); }
        if (over || down) { g.setColour(red.withAlpha(down ? 0.45f : 0.14f)); g.fillRoundedRectangle(b, 6); }
    }
};

struct Arrow : HotButton {
    bool left;
    Arrow(bool isLeft) : HotButton(isLeft ? "Previous instrument" : "Next instrument"), left(isLeft) {}
    void paintButton(G& g, bool over, bool down) override {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float d = left ? -1.0f : 1.0f, s = down ? 8.0f : 11.0f;
        juce::Path p;
        p.addTriangle(c.x + d * s, c.y, c.x - d * s, c.y - s, c.x - d * s, c.y + s);
        g.setColour(over ? juce::Colour(0xffc01818) : juce::Colour(0xff161212));
        g.fillPath(p);
    }
};

// Rotary parameter drawn over the knob cap that is already in the artwork.
struct Knob : juce::Slider {
    juce::String suffix; int decimals;
    Knob(const juce::String& s, int d) : suffix(s), decimals(d) {
        setSliderStyle(juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    }
    void paint(G& g) override {
        const juce::Point<float> c(70, 70);
        const float a0 = -2.35f, a = a0 + 4.7f * (float) valueToProportionOfLength(getValue());
        juce::Path track, lit;
        track.addCentredArc(c.x, c.y, 56, 56, 0, a0, -a0, true);
        lit.addCentredArc(c.x, c.y, 56, 56, 0, a0, a, true);
        g.setColour(juce::Colour(0x66301010)); g.strokePath(track, juce::PathStrokeType(4));
        const float boost = isMouseOverOrDragging() ? 1.7f : 1.0f;
        g.setColour(red.withAlpha(0.14f * boost)); g.strokePath(lit, juce::PathStrokeType(15));
        g.setColour(red.withAlpha(0.30f * boost)); g.strokePath(lit, juce::PathStrokeType(8));
        g.setColour(juce::Colour(0xffff6a5a));     g.strokePath(lit, juce::PathStrokeType(3));
        g.setColour(juce::Colours::white);
        g.drawLine({ c.getPointOnCircumference(18, a), c.getPointOnCircumference(43, a) }, 4.5f);
        g.setColour(silver);
        g.setFont(juce::FontOptions(20.0f));
        g.drawText(juce::String(getValue(), decimals) + suffix, 17, 138, 106, 26, juce::Justification::centred);
    }
};

struct Keys : juce::Component {
    static constexpr int lowNote = 36, numWhite = 33;
    static constexpr float ww = 40.0f;
    juce::MidiKeyboardState& state;
    int held = -1;
    std::array<bool, 128> lit {};
    std::function<void(juce::Point<float>)> onStrike;
    Keys(juce::MidiKeyboardState& s) : state(s) {}

    static bool isBlack(int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
    R keyRect(int note) const {
        int whites = 0;
        for (int n = lowNote; n < note; ++n) whites += ! isBlack(n);
        if (! isBlack(note)) return { whites * ww, 0, ww, (float) getHeight() };
        const int k = note % 12;
        const float shift = (k == 1 || k == 6) ? -3.0f : (k == 3 || k == 10) ? 3.0f : 0.0f;
        return { whites * ww - 12.5f + shift, 0, 25, 116 };
    }
    int noteAt(juce::Point<float> p) const {
        for (bool black : { true, false })
            for (int n = lowNote; n <= 91; ++n)
                if (isBlack(n) == black && keyRect(n).contains(p)) return n;
        return -1;
    }
    void paint(G& g) override {
        g.fillAll(juce::Colour(0xff0d0a0a));
        for (bool black : { false, true })
            for (int n = lowNote; n <= 91; ++n) {
                if (isBlack(n) != black) continue;
                auto r = keyRect(n);
                const bool on = lit[(size_t) n];
                const auto top = on ? juce::Colour(0xff8a0c0c) : juce::Colour(black ? 0xff070606 : 0xffcfc7bc);
                const auto bot = on ? juce::Colour(0xffff4a3a) : juce::Colour(black ? 0xff2a2524 : 0xfff1ebe1);
                g.setGradientFill(juce::ColourGradient(top, 0, 0, bot, 0, r.getHeight() * 0.6f, false));
                g.fillRoundedRectangle(r.reduced(1.2f, 0).translated(0, on ? 2.0f : 0.0f), 4);
                if (black) { g.setColour(juce::Colours::white.withAlpha(0.12f));
                             g.fillRect(r.getX() + 5, r.getBottom() - 14, r.getWidth() - 10, 3.0f); }
            }
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.6f), 0, 0, juce::Colours::transparentBlack, 0, 22, false));
        g.fillRect(0, 0, getWidth(), 22);
    }
    void update() {   // follow MIDI from FL Studio as well as the mouse
        bool changed = false;
        for (int n = lowNote; n <= 91; ++n) {
            const bool on = state.isNoteOnForChannels(0xffff, n);
            if (on != lit[(size_t) n]) {
                lit[(size_t) n] = on; changed = true;
                if (on && onStrike) onStrike(keyRect(n).getCentre().withY(8).translated((float) getX(), (float) getY()));
            }
        }
        if (changed) repaint();
    }
    void press(const juce::MouseEvent& e) {
        const int n = noteAt(e.position);
        if (n == held) return;
        if (held >= 0) state.noteOff(1, held, 0.0f);
        held = n;
        if (n >= 0) state.noteOn(1, n, juce::jlimit(0.25f, 1.0f, e.position.y / keyRect(n).getHeight()));
    }
    void mouseDown(const juce::MouseEvent& e) override { press(e); }
    void mouseDrag(const juce::MouseEvent& e) override { press(e); }
    void mouseUp(const juce::MouseEvent&) override { if (held >= 0) state.noteOff(1, held, 0.0f); held = -1; }
    ~Keys() override { if (held >= 0) state.noteOff(1, held, 0.0f); }
};

// Background, preset name, VU needle and the face that lights up when you play.
struct Panel : juce::Component {
    KeysProcessor& proc;
    juce::Image art;
    float needle = 0, glow = 0;
    Panel(KeysProcessor& p) : proc(p),
        art(juce::ImageCache::getFromMemory(BinaryData::background_png, BinaryData::background_pngSize)) { setOpaque(true); }
    void paint(G& g) override {
        g.drawImageAt(art, 0, 0);
        if (glow > 0.01f) {
            juce::Path eyes;   // corners of the two square eyes in the artwork
            eyes.addQuadrilateral(130, 141, 255, 141, 264, 236, 141, 246);
            eyes.addQuadrilateral(346, 123, 459, 99, 474, 190, 363, 212);
            g.setColour(red.withAlpha(glow * 0.25f)); g.strokePath(eyes, juce::PathStrokeType(18));
            g.setColour(red.withAlpha(glow * 0.85f)); g.fillPath(eyes);
        }
        const juce::Point<float> pivot(851, 471);
        const float an = -0.67f + 1.34f * needle;
        g.saveState();
        g.reduceClipRegion(600, 160, 510, 238);
        g.setColour(juce::Colour(0xff201a18));
        g.drawLine({ pivot, pivot.getPointOnCircumference(262, an) }, 3.5f);
        g.restoreState();
        g.setColour(juce::Colour(0xff1c1715));
        g.setFont(juce::FontOptions(27.0f));
        g.drawText(csk::presets[juce::jlimit(0, csk::numPresets - 1, (int) proc.value("preset"))].name,
                   731, 341, 240, 36, juce::Justification::centred);
    }
};

struct InfoCard : juce::Component {
    void paint(G& g) override {
        g.fillAll(juce::Colour(0xc0000000));
        const R card(410, 290, 600, 390);
        g.setColour(juce::Colour(0xff170d0d)); g.fillRoundedRectangle(card, 18);
        g.setColour(red); g.drawRoundedRectangle(card, 18, 3);
        g.setColour(silver);
        g.setFont(juce::FontOptions(42.0f, juce::Font::bold));
        g.drawText("COMO SE KEYS", card.withHeight(100), juce::Justification::centred);
        g.setFont(juce::FontOptions(24.0f));
        g.drawFittedText("by BbyTeared Tech\nVersion 1.0\n\nDrag knobs up and down, double-click to reset.\n"
                         "Click lower on a key to play it harder.\nSustain pedal is supported.\n\nClick anywhere to close.",
                         card.withTrimmedTop(90).reduced(30, 10).toNearestInt(), juce::Justification::centred, 10);
    }
    void mouseDown(const juce::MouseEvent&) override { setVisible(false); }
};

class KeysEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    KeysEditor(KeysProcessor& p) : AudioProcessorEditor(p), proc(p), panel(p), keys(p.keyboard) {
        addAndMakeVisible(panel);
        panel.setBounds(0, 0, W, H);

        const char* ids[] = { "tone", "reverb", "attack", "release", "volume" };
        Knob* knobs[] = { &tone, &reverb, &attack, &release, &volume };
        const int cx[] = { 317, 547, 777, 1008, 1242 };
        for (int i = 0; i < 5; ++i) {
            panel.addAndMakeVisible(*knobs[i]);
            knobs[i]->setBounds(cx[i] - 70, 519, 140, 166);
            attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, ids[i], *knobs[i]);
            knobs[i]->setDoubleClickReturnValue(true, p.apvts.getParameter(ids[i])->convertFrom0to1(
                                                       p.apvts.getParameter(ids[i])->getDefaultValue()));
            knobs[i]->updateText();
        }
        add(pianoBtn,  { 462, 220, 82, 69 }, Fx::keys,   [this] { instrumentMenu(); });
        add(layerBtn,  { 463, 310, 81, 69 }, Fx::layers, [this] { set("layer", proc.value("layer") > 0.5f ? 0.0f : 1.0f); });
        add(gearBtn,   { 1174, 220, 81, 68 }, Fx::gear,  [this] { settingsMenu(); });
        add(infoBtn,   { 1174, 310, 81, 68 }, Fx::info,  [this] { info.setVisible(true); info.toFront(false); });
        add(prevBtn,   { 678, 334, 50, 50 }, Fx::arrow,  [this] { step(-1); });
        add(nextBtn,   { 974, 334, 50, 50 }, Fx::arrow,  [this] { step(1); });
        add(insta1,    { 80, 6, 122, 30 }, Fx::social,   [] { juce::URL("https://www.instagram.com/555mau_/").launchInDefaultBrowser(); });
        add(insta2,    { 208, 6, 180, 30 }, Fx::social,  [] { juce::URL("https://www.instagram.com/llosemynumber/").launchInDefaultBrowser(); });

        panel.addAndMakeVisible(keys);
        keys.setBounds(51, 741, 1320, 196);
        keys.onStrike = [this](juce::Point<float> at) { fx.spray(at, 7, 6.0f); panel.glow = 1.0f; };

        panel.addAndMakeVisible(fx);
        fx.setBounds(0, 0, W, H);
        panel.addChildComponent(info);
        info.setBounds(0, 0, W, H);

        setResizable(true, true);
        setResizeLimits(710, 513, 1420, 1026);
        getConstrainer()->setFixedAspectRatio((double) W / H);
        const int width = juce::jlimit(710, 1420, (int) p.apvts.state.getProperty("uiWidth", 994));
        setSize(width, juce::roundToInt(width * (double) H / W));
        startTimerHz(30);

        if (! p.introAlreadyPlayed) {   // once per plugin instance, the first time its window opens
            p.introAlreadyPlayed = true;
            if (p.value("intro") > 0.5f) p.playIntro();
        }
    }
    ~KeysEditor() override { juce::PopupMenu::dismissAllActiveMenus(); }

    void resized() override {
        panel.setTransform(juce::AffineTransform::scale(getWidth() / (float) W));
        proc.apvts.state.setProperty("uiWidth", getWidth(), nullptr);
    }

private:
    void add(HotButton& b, juce::Rectangle<int> r, Fx kind, std::function<void()> action) {
        panel.addAndMakeVisible(b);
        b.setBounds(r);
        b.onClick = [this, &b, kind, action] { fx.burst(kind, b.getBounds().toFloat().getCentre()); action(); };
    }
    void set(const char* id, float v) {
        if (auto* p = proc.apvts.getParameter(id)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(v));
            p->endChangeGesture();
        }
    }
    void choose(int i) {
        const auto& pr = csk::presets[i];
        set("preset", (float) i); set("tone", pr.tone); set("reverb", pr.reverb); set("release", pr.release);
        panel.repaint();
    }
    void step(int d) { choose(((int) proc.value("preset") + d + csk::numPresets) % csk::numPresets); }
    void show(juce::PopupMenu& m, juce::Component& target, std::function<void(int)> then) {
        juce::Component::SafePointer<KeysEditor> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target).withParentComponent(this),
                        [safe, then](int r) { if (safe != nullptr && r > 0) then(r); });
    }
    void instrumentMenu() {
        juce::PopupMenu m;
        for (int i = 0; i < csk::numPresets; ++i) {
            if (csk::presets[i].sample == 0) m.addSectionHeader("Your one-shots");
            m.addItem(i + 1, csk::presets[i].name, true, i == (int) proc.value("preset"));
        }
        show(m, pianoBtn, [this](int r) { choose(r - 1); });
    }
    void settingsMenu() {
        juce::PopupMenu m;
        const int curve = (int) proc.value("curve"), width = (int) proc.value("width");
        const bool intro = proc.value("intro") > 0.5f;
        m.addSectionHeader("Velocity curve");
        m.addItem(1, "Soft", true, curve == 0); m.addItem(2, "Linear", true, curve == 1); m.addItem(3, "Hard", true, curve == 2);
        m.addSectionHeader("Stereo width");
        m.addItem(4, "Mono", true, width == 0); m.addItem(5, "Normal", true, width == 1); m.addItem(6, "Wide", true, width == 2);
        m.addSeparator();
        m.addItem(7, "Play intro sound on open", true, intro);
        m.addItem(8, "Play intro sound now");
        m.addItem(9, "Stop all notes");
        show(m, gearBtn, [this, intro](int r) {
            if (r <= 3) set("curve", (float) (r - 1));
            else if (r <= 6) set("width", (float) (r - 4));
            else if (r == 7) set("intro", intro ? 0.0f : 1.0f);
            else if (r == 8) proc.playIntro();
            else { proc.keyboard.allNotesOff(0); proc.panic = true; }
        });
    }
    void timerCallback() override {
        const float db = juce::Decibels::gainToDecibels(proc.meter.load(), -48.0f);
        const float target = juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f);
        proc.meter.store(proc.meter.load() * 0.8f);
        const float old = panel.needle, oldGlow = panel.glow;
        panel.needle += (target - panel.needle) * 0.35f;
        panel.glow *= 0.86f;
        if (std::abs(old - panel.needle) > 0.001f) panel.repaint(600, 160, 510, 238);
        if (oldGlow > 0.01f || panel.glow > 0.01f) panel.repaint(110, 80, 390, 190);
        const int preset = (int) proc.value("preset");
        if (preset != lastPreset) { lastPreset = preset; panel.repaint(600, 160, 510, 238); }
        layerBtn.setToggleState(proc.value("layer") > 0.5f, juce::dontSendNotification);
        keys.update();
        fx.tick();
    }

    KeysProcessor& proc;
    Panel panel;
    Keys keys;
    FxLayer fx;
    InfoCard info;
    Knob tone { " dB", 2 }, reverb { " %", 0 }, attack { " ms", 1 }, release { " ms", 0 }, volume { " dB", 1 };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachments[5];
    HotButton pianoBtn { "Choose instrument" }, layerBtn { "Octave layer" }, gearBtn { "Settings" }, infoBtn { "About" },
              insta1 { "Open @555mau_ on Instagram", "555mau_" },
              insta2 { "Open @llosemynumber on Instagram", "llosemynumber" };
    Arrow prevBtn { true }, nextBtn { false };
    juce::TooltipWindow tooltips { this, 700 };
    int lastPreset = -1;
};
} // namespace

juce::AudioProcessorEditor* KeysProcessor::createEditor() { return new KeysEditor(*this); }
