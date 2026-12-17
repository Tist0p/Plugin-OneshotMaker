#include "../Source/OnnxAudioEngine.h"
#include "../Source/PromptConditioner.h"
#include "../Source/SampleHistory.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main()
{
    // 1. Test verrouillage tonalite F1 = 43.65 Hz & G1 = 49.00 Hz
    {
        const auto f1 = PromptConditioner::parsePromptToDsp("kick trap lourd", "Trap / Hip-Hop", 750, 6);
        assert(std::abs(f1.endFreqHz - 43.65) < 0.01);
        assert(f1.tailShape == TailShape::Boomy);

        const auto g1 = PromptConditioner::parsePromptToDsp("kick house sec", "House", 320, 8);
        assert(std::abs(g1.endFreqHz - 49.00) < 0.01);
        assert(g1.tailShape == TailShape::Tight);
    }

    // 2. Test vecteur conditioning[128] (historique + slots V.1 + mots-cles T3.2 + embedding 64-D)
    {
        const auto vec = PromptConditioner::encodeConditioningVector(
            "Kick 909 techno warehouse rumble industriel sec et sature", "Techno", 360, 49.0);
        assert(std::abs(vec[0] - 0.30f) < 0.001f); // 360 / 1200
        assert(vec[2] == 1.0f);                   // Techno one-hot
        assert(vec[11] == 1.0f);                  // "sec"
        assert(vec[29] == 1.0f);                  // "sature"
        assert(vec[30] == 1.0f);                  // "industriel"
        for (size_t s = 35; s <= 40; ++s)
            assert(vec[s] == 0.0f);               // slots reserves V.1 intacts
        assert(vec[41] == 1.0f);                  // "909"
        assert(vec[43] == 1.0f);                  // "rumble" / "warehouse"

        float embSqNorm = 0.0f;
        for (size_t s = 64; s < 128; ++s)
            embSqNorm += vec[s] * vec[s];
        assert(std::abs(embSqNorm - 1.0f) < 0.002f); // embedding 64-D normalise L2

        const auto tokA = PromptConditioner::tokenizePromptForTextEncoder("Kick 909 rumble", "Techno");
        const auto tokB = PromptConditioner::tokenizePromptForTextEncoder("kick 909 rumble", "Techno");
        assert(tokA.tokenIds[0] == 1);
        assert(tokA.tokenIds == tokB.tokenIds);
        assert(tokA.attentionMask == tokB.attentionMask);
    }

    // 3. Test synthese audio & export WAV temporaire
    {
        OnnxAudioEngine engine;
        KickGenerationRequestParams req;
        req.prompt = "Kick techno sec punchy";
        req.genre = "Techno";
        req.durationMs = 360;
        req.lockedKeyIndex = 8; // G1 (49.00 Hz)

        const auto res = engine.renderKickOneShot(req);
        assert(res.buffer != nullptr);
        assert(res.buffer->getNumChannels() == 2);
        assert(res.buffer->getNumSamples() == static_cast<int>(0.360 * 44100.0));

        const float* data = res.buffer->getReadPointer(0);
        float maxVal = 0.0f;
        for (int i = 0; i < res.buffer->getNumSamples(); ++i)
        {
            assert(std::isfinite(data[i]));
            maxVal = std::max(maxVal, std::abs(data[i]));
        }
        assert(maxVal > 0.85f && maxVal <= 0.97f);
        assert(std::abs(data[res.buffer->getNumSamples() - 1]) < 0.01f);

        const auto tempWav = engine.writeTempWavForDragDrop(*res.buffer, "ctest_kick_g1");
        assert(tempWav.existsAsFile());
        assert(tempWav.getSize() > 1000);
        tempWav.deleteFile();

        const auto tempMp3 = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                 .getChildFile("ctest_kick_g1.mp3");
        assert(engine.exportMp3ToFile(*res.buffer, tempMp3, 320));
        assert(tempMp3.existsAsFile());
        assert(tempMp3.getSize() > 1000);
        juce::MemoryBlock mp3Bytes;
        assert(tempMp3.loadFileAsData(mp3Bytes));
        assert(mp3Bytes.getSize() > 2);
        const auto* raw = static_cast<const unsigned char*>(mp3Bytes.getData());
        assert(raw[0] == 0xFF && (raw[1] & 0xE0) == 0xE0);
        tempMp3.deleteFile();
    }

#ifdef HAS_ONNXRUNTIME
    // 4. Test inference ONNX Runtime locale (si oneshot_kick_int8.onnx est present)
    {
        OnnxAudioEngine onnxEngine;
        if (onnxEngine.autoDiscoverDefaultModel())
        {
            assert(onnxEngine.isModelLoaded());
            assert(onnxEngine.getLoadedModelName() == "oneshot_kick_int8.onnx");

            KickGenerationRequestParams req;
            req.prompt = "Kick techno industriel sec";
            req.genre = "Techno";
            req.durationMs = 380;
            req.lockedKeyIndex = 8; // G1 (49.00 Hz)

            const auto res = onnxEngine.renderKickOneShot(req);
            assert(res.usedOnnxModel);
            assert(res.statusMessage.contains("oneshot_kick_int8.onnx"));
            assert(res.buffer != nullptr);
            assert(res.buffer->getNumSamples() == static_cast<int>(0.380 * 44100.0));

            const float* data = res.buffer->getReadPointer(0);
            float maxVal = 0.0f;
            for (int i = 0; i < res.buffer->getNumSamples(); ++i)
            {
                assert(std::isfinite(data[i]));
                maxVal = std::max(maxVal, std::abs(data[i]));
            }
            assert(maxVal > 0.85f && maxVal <= 0.97f);
            assert(std::abs(data[res.buffer->getNumSamples() - 1]) < 0.01f);
            std::cout << "OneShotForge ONNX Inference C++ Test OK ("
                      << onnxEngine.getLoadedModelName() << ")\n";
        }
        else
        {
            std::cout << "OneShotForge ONNX model not found in default paths, skipping ONNX inference check\n";
        }
    }
#endif

    // 5. Test SampleHistoryStore (FIFO max 10 + rappel par ID)
    {
        SampleHistoryStore store;
        for (int i = 0; i < 12; ++i)
        {
            SampleHistoryEntry entry;
            entry.prompt = "Kick #" + juce::String(i);
            entry.genre = "Techno";
            entry.dspParams.durationMs = 300 + i * 10;
            entry.dspParams.suggestedFilename = "kick_hist_" + juce::String(i);
            entry.usedOnnxModel = (i % 2 == 0);
            store.push(std::move(entry));
        }

        assert(store.size() == SampleHistoryStore::kMaxEntries);
        auto newest = store.getByIndex(0);
        assert(newest.has_value());
        assert(newest->prompt == "Kick #11");
        assert(store.indexOfId(newest->id) == 0);

        auto byId = store.getById(newest->id);
        assert(byId.has_value() && byId->dspParams.durationMs == 410);
        assert(store.removeById(newest->id));
        assert(store.size() == SampleHistoryStore::kMaxEntries - 1);
    }

    // 6. Test reprocessRawMonoWithDsp (preservation ONNX lors des ajustements DSP)
    {
        OnnxAudioEngine engine;
        std::vector<float> fakeRaw(52920, 0.0f);
        for (size_t i = 0; i < fakeRaw.size(); ++i)
        {
            const double t = static_cast<double>(i) / 44100.0;
            fakeRaw[i] = static_cast<float>(0.8 * std::sin(2.0 * 3.14159265 * 48.0 * t) * std::exp(-t / 0.18));
        }

        auto dsp = PromptConditioner::parsePromptToDsp("kick trap f1", "Trap / Hip-Hop", 450, 6);
        const auto reprocessed = engine.reprocessRawMonoWithDsp(fakeRaw, dsp);
        assert(reprocessed.usedOnnxModel);
        assert(reprocessed.rawOnnxMono.size() == 52920);
        assert(reprocessed.buffer != nullptr);
        assert(reprocessed.buffer->getNumSamples() == static_cast<int>(0.450 * 44100.0));

        const float* data = reprocessed.buffer->getReadPointer(0);
        float maxVal = 0.0f;
        for (int i = 0; i < reprocessed.buffer->getNumSamples(); ++i)
        {
            assert(std::isfinite(data[i]));
            maxVal = std::max(maxVal, std::abs(data[i]));
        }
        assert(maxVal > 0.85f && maxVal <= 0.97f);
        assert(std::abs(data[reprocessed.buffer->getNumSamples() - 1]) < 0.01f);
    }

    // 7. Test influence forte du texte (meme genre, meme tonalite) & equilibre spectral chaud
    {
        auto computeWarmDominance = [](const juce::AudioBuffer<float>& buf) -> double {
            juce::IIRFilter lowSplit;
            lowSplit.setCoefficients(juce::IIRCoefficients::makeLowPass(44100.0, 260.0, 0.707));
            const float* s = buf.getReadPointer(0);
            const int n = buf.getNumSamples();
            double lowSq = 0.0;
            double highSq = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double lo = static_cast<double>(lowSplit.processSingleSampleRaw(s[i]));
                const double hi = static_cast<double>(s[i]) - lo;
                lowSq += lo * lo;
                highSq += hi * hi;
            }
            return std::sqrt(lowSq / std::max(1, n)) / std::max(1e-6, std::sqrt(highSq / std::max(1, n)));
        };

        auto computeMeanL1 = [](const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b) -> double {
            const int n = std::min(a.getNumSamples(), b.getNumSamples());
            const float* pa = a.getReadPointer(0);
            const float* pb = b.getReadPointer(0);
            double acc = 0.0;
            for (int i = 0; i < n; ++i)
                acc += std::abs(pa[i] - pb[i]);
            return acc / std::max(1, n);
        };

        OnnxAudioEngine engine;
        KickGenerationRequestParams softReq;
        softReq.prompt = "kick doux feutre lofi sombre sans click court";
        softReq.genre = "Techno";
        softReq.durationMs = 380;
        softReq.lockedKeyIndex = 8; // G1

        KickGenerationRequestParams hardReq;
        hardReq.prompt = "kick industriel distordu laser cliquant 808 rumble";
        hardReq.genre = "Techno";
        hardReq.durationMs = 380;
        hardReq.lockedKeyIndex = 8; // G1

        const auto softRes = engine.renderKickOneShot(softReq);
        const auto hardRes = engine.renderKickOneShot(hardReq);
        assert(computeMeanL1(*softRes.buffer, *hardRes.buffer) > 0.05);
        assert(computeWarmDominance(*softRes.buffer) > 1.6);

#ifdef HAS_ONNXRUNTIME
        if (engine.autoDiscoverDefaultModel())
        {
            const auto onnxSoft = engine.renderKickOneShot(softReq);
            const auto onnxHard = engine.renderKickOneShot(hardReq);
            assert(onnxSoft.usedOnnxModel && onnxHard.usedOnnxModel);
            assert(computeMeanL1(*onnxSoft.buffer, *onnxHard.buffer) > 0.05);
            assert(computeWarmDominance(*onnxSoft.buffer) > 1.5);
        }
#endif
    }

    std::cout << "OneShotForge C++ EngineTests OK\n";
    return 0;
}
