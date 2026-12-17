#include "../Source/OnnxAudioEngine.h"
#include "../Source/PromptConditioner.h"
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

    // 2. Test vecteur conditioning[128]
    {
        const auto vec = PromptConditioner::encodeConditioningVector(
            "Kick techno industriel sec et sature", "Techno", 360, 49.0);
        assert(std::abs(vec[0] - 0.30f) < 0.001f); // 360 / 1200
        assert(vec[2] == 1.0f);                   // Techno one-hot
        assert(vec[11] == 1.0f);                  // "sec"
        assert(vec[29] == 1.0f);                  // "sature"
        assert(vec[30] == 1.0f);                  // "industriel"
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

    std::cout << "OneShotForge C++ EngineTests OK\n";
    return 0;
}
