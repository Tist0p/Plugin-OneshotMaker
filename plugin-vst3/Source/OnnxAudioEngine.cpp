#include "OnnxAudioEngine.h"
#include <cmath>
#include <random>

#ifdef HAS_ONNXRUNTIME
#include <onnxruntime_cxx_api.h>
#endif

OnnxAudioEngine::OnnxAudioEngine() = default;
OnnxAudioEngine::~OnnxAudioEngine() = default;

bool OnnxAudioEngine::loadModel(const juce::File& onnxModelFile)
{
    if (!onnxModelFile.existsAsFile())
        return false;

#ifdef HAS_ONNXRUNTIME
    // Initialisation Ort::Env + Ort::Session avec le modèle quantifié INT8
    // Ort::SessionOptions opts; opts.SetIntraOpNumThreads(2);
    modelLoaded = true;
    return true;
#else
    modelLoaded = false;
    return false;
#endif
}

juce::AudioBuffer<float> OnnxAudioEngine::generateKickOneShot(const KickGenerationRequest& req)
{
    const double durationSec = juce::jlimit(0.15, 1.25, req.durationMs / 1000.0);
    const int numSamples = static_cast<int>(durationSec * kSampleRate);

    juce::AudioBuffer<float> outBuffer(2, numSamples);
    outBuffer.clear();

    // TODO (étape ONNX) : exécuter session->Run(...) avec latent_z [1, 64] + conditioning [1, 128]
    // Fallback DSP de secours si le fichier .onnx n'est pas encore chargé :
    const double endHz = req.lockedSubHz > 20.0 ? req.lockedSubHz : 50.0;
    const double startHz = 230.0;
    const double pitchTau = 0.038 / 3.2;
    const double bodyTau = (durationSec * 0.72) / 2.6;

    double phase = 0.0;
    for (int i = 0; i < numSamples; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const double instHz = endHz + (startHz - endHz) * std::exp(-t / pitchTau);
        phase += (2.0 * juce::MathConstants<double>::pi * instHz) / kSampleRate;

        const double env = std::exp(-t / bodyTau);
        const float sample = static_cast<float>(std::sin(phase) * env * 0.92);

        outBuffer.setSample(0, i, sample);
        outBuffer.setSample(1, i, sample);
    }

    return outBuffer;
}

juce::File OnnxAudioEngine::writeTempWavForDragDrop(const juce::AudioBuffer<float>& buffer,
                                                    const juce::String& baseName)
{
    auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getChildFile("OneShotForge");
    tempDir.createDirectory();

    const juce::String safeName = baseName.isNotEmpty() ? baseName : "oneshot_kick";
    auto wavFile = tempDir.getChildFile(safeName + ".wav");
    wavFile.deleteFile();

    juce::WavAudioFormat wavFormat;
    if (auto stream = std::unique_ptr<juce::FileOutputStream>(wavFile.createOutputStream()))
    {
        std::unique_ptr<juce::AudioFormatWriter> writer(
            wavFormat.createWriterFor(stream.get(), kSampleRate, static_cast<unsigned int>(buffer.getNumChannels()), 24, {}, 0));
        if (writer != nullptr)
        {
            stream.release(); // writer prend possession du stream
            writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
        }
    }

    return wavFile;
}
