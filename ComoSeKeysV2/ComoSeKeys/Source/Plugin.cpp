#include "Plugin.h"
#include "BinaryData.h"

KeysProcessor::KeysProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", layout())
{
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(
        new juce::MemoryInputStream(BinaryData::intro_wav, (size_t) BinaryData::intro_wavSize, false), true));
    if (reader != nullptr) {
        introRate = reader->sampleRate;
        intro.setSize(2, (int) reader->lengthInSamples);
        reader->read(&intro, 0, intro.getNumSamples(), 0, true, true);
    }
    for (int i = 0; i < csk::numSamples; ++i) {   // Assets/keys1.wav ... keys7.wav
        int size = 0;
        const auto name = "keys" + juce::String(i + 1) + "_wav";
        const char* data = BinaryData::getNamedResource(name.toRawUTF8(), size);
        if (data == nullptr) continue;
        std::unique_ptr<juce::AudioFormatReader> r(wav.createReaderFor(
            new juce::MemoryInputStream(data, (size_t) size, false), true));
        if (r == nullptr) continue;
        auto& b = oneShots[i];
        b.setSize(2, (int) r->lengthInSamples);
        r->read(&b, 0, b.getNumSamples(), 0, true, true);
        engine.setSample(i, { b.getReadPointer(0), b.getReadPointer(1), b.getNumSamples(), r->sampleRate });
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout KeysProcessor::layout()
{
    using F = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using B = juce::AudioParameterBool;
    juce::StringArray names;
    for (auto& p : csk::presets) names.add(p.name);
    auto id = [](const char* s) { return juce::ParameterID { s, 1 }; };
    auto range = [](float lo, float hi, float mid) {
        juce::NormalisableRange<float> r(lo, hi);
        r.setSkewForCentre(mid);
        return r;
    };
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<F>(id("tone"), "Tone", juce::NormalisableRange<float>(-12, 12), 0.0f),
          std::make_unique<F>(id("reverb"), "Reverb", juce::NormalisableRange<float>(0, 100), 24.0f),
          std::make_unique<F>(id("attack"), "Attack", range(0.5f, 500, 30), 5.0f),
          std::make_unique<F>(id("release"), "Release", range(30, 3000, 320), 320.0f),
          std::make_unique<F>(id("volume"), "Volume", juce::NormalisableRange<float>(-36, 6), 0.0f),
          std::make_unique<C>(id("preset"), "Instrument", names, 0),
          std::make_unique<B>(id("layer"), "Octave Layer", false),
          std::make_unique<C>(id("width"), "Stereo Width", juce::StringArray { "Mono", "Normal", "Wide" }, 1),
          std::make_unique<C>(id("curve"), "Velocity Curve", juce::StringArray { "Soft", "Linear", "Hard" }, 1),
          std::make_unique<B>(id("intro"), "Intro Sound", true));
    return l;
}

csk::Params KeysProcessor::params() const
{
    csk::Params p;
    p.toneDb = value("tone");       p.reverb = value("reverb");
    p.attackMs = value("attack");   p.releaseMs = value("release");
    p.volumeDb = value("volume");   p.preset = (int) value("preset");
    p.layer = value("layer") > 0.5f;
    const int w = (int) value("width");
    p.width = w == 0 ? 0.0f : (w == 1 ? 1.0f : 1.7f);
    p.velCurve = (int) value("curve");
    return p;
}

void KeysProcessor::prepareToPlay(double sampleRate, int)
{
    hostRate = sampleRate;
    engine.prepare(sampleRate);
    keyboard.reset();
    introPos = -1.0;
}

void KeysProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n == 0 || buffer.getNumChannels() < 2) return;

    const auto p = params();
    if (panic.exchange(false)) engine.reset();
    keyboard.processNextMidiBuffer(midi, 0, n, true);  // adds clicks on the on-screen keys

    auto* l = buffer.getWritePointer(0);
    auto* r = buffer.getWritePointer(1);
    int pos = 0;
    auto renderTo = [&](int end) { if (end > pos) { engine.render(l + pos, r + pos, end - pos, p); pos = end; } };

    for (const auto meta : midi) {
        renderTo(juce::jlimit(0, n, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn())                       engine.noteOn(m.getNoteNumber(), m.getFloatVelocity(), p);
        else if (m.isNoteOff())                 engine.noteOff(m.getNoteNumber(), p);
        else if (m.isSustainPedalOn())          engine.setPedal(true, p);
        else if (m.isSustainPedalOff())         engine.setPedal(false, p);
        else if (m.isAllSoundOff())             engine.reset();
        else if (m.isAllNotesOff())             { engine.setPedal(false, p); for (int k = 0; k < 128; ++k) engine.noteOff(k, p); }
    }
    renderTo(n);

    if (introRequest.exchange(false) && ! isNonRealtime()) introPos = 0.0;
    if (introPos >= 0.0 && intro.getNumSamples() > 1) {
        const double step = introRate / hostRate;
        for (int i = 0; i < n; ++i) {
            const int k = (int) introPos;
            if (k >= intro.getNumSamples() - 1) { introPos = -1.0; break; }
            const float frac = (float) (introPos - k);
            for (int c = 0; c < 2; ++c) {
                const float a = intro.getSample(c, k), b = intro.getSample(c, k + 1);
                buffer.addSample(c, i, (a + (b - a) * frac) * 0.85f);
            }
            introPos += step;
        }
    }
    meter.store(juce::jmax(buffer.getMagnitude(0, n), meter.load() * 0.9f));
    midi.clear();
}

void KeysProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, dest);
}

void KeysProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KeysProcessor(); }
