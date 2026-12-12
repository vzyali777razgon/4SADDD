#include "PluginProcessor.h"
#include "PluginEditor.h"

SadAudioProcessor::SadAudioProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "STATE", createLayout (rack))
{
    rack.attach (apvts);
    masterOn = apvts.getRawParameterValue ("master_on");
}

sad::Layout SadAudioProcessor::createLayout (sad::Rack& r)
{
    sad::Layout layout;
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "master_on", 1 }, "Power", true));
    r.addParameters (layout);
    return layout;
}

void SadAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock,
                                  (juce::uint32) juce::jmax (1, getTotalNumOutputChannels()) };
    rack.prepare (spec);
    rack.reset();
    setLatencySamples (rack.getLatency());
}

bool SadAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void SadAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (masterOn->load() < 0.5f)
        return;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                rack.setBpm (*bpm);

    rack.process (buffer);
}

juce::AudioProcessorEditor* SadAudioProcessor::createEditor()
{
    return new SadAudioProcessorEditor (*this);
}

void SadAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("order", rack.getOrderString(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void SadAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (vt);
            if (vt.hasProperty ("order"))
                rack.setOrderFromString (vt.getProperty ("order").toString());
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SadAudioProcessor();
}
