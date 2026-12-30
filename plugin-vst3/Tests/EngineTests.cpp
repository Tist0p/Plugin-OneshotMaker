#include "../Source/AudioPostChain.h"
#include "../Source/FeedbackStore.h"
#include "../Source/OnnxAudioEngine.h"
#include "../Source/PromptConditioner.h"
#include "../Source/SampleHistory.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>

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

    // 8. Test V.1 Percussions (Snare=1, Hi-Hat=2, OpenHat=6, Tom=7) + conditionnement & SampleHistory
    {
        const auto snareDsp = PromptConditioner::parsePromptToDsp("snare sec claquant studio", "Trap / Hip-Hop", 320, 0, 1);
        const auto hatDsp   = PromptConditioner::parsePromptToDsp("hihat metallique sec", "Techno", 220, 0, 2);
        const auto openDsp  = PromptConditioner::parsePromptToDsp("openhat brillant 909", "House", 540, 0, 6);
        const auto tomDsp   = PromptConditioner::parsePromptToDsp("tom grave rond", "Techno", 420, 8, 7);

        assert(snareDsp.suggestedFilename.startsWith("snare_"));
        assert(hatDsp.suggestedFilename.startsWith("hihat_"));
        assert(openDsp.suggestedFilename.startsWith("openhat_"));
        assert(tomDsp.suggestedFilename.startsWith("tom_"));
        assert(hatDsp.lowpassCutoffHz >= 2600.0);
        assert(std::abs(tomDsp.endFreqHz - 49.00) < 0.01);

        const auto vSnare = PromptConditioner::encodeConditioningVector("snare", "Trap / Hip-Hop", 320, 0.0, nullptr, 1);
        const auto vHat   = PromptConditioner::encodeConditioningVector("hihat", "Techno", 220, 0.0, nullptr, 2);
        const auto vOpen  = PromptConditioner::encodeConditioningVector("openhat", "House", 540, 0.0, nullptr, 6);
        const auto vTom   = PromptConditioner::encodeConditioningVector("tom", "Techno", 420, 49.0, nullptr, 7);
        assert(vSnare[35] == 1.0f && vSnare[36] == 0.0f);
        assert(vHat[36]   == 1.0f && vHat[35]   == 0.0f);
        assert(vOpen[37]  == 1.0f && vOpen[38]  == 0.0f);
        assert(vTom[38]   == 1.0f && vTom[37]   == 0.0f);

        OnnxAudioEngine engine;
        const auto rSnare = engine.renderFromDspParams("snare sec", "Trap / Hip-Hop", snareDsp, false, 11, 1);
        const auto rHat   = engine.renderFromDspParams("hihat sec", "Techno", hatDsp, false, 22, 2);
        const auto rOpen  = engine.renderFromDspParams("openhat", "House", openDsp, false, 33, 6);
        const auto rTom   = engine.renderFromDspParams("tom grave", "Techno", tomDsp, false, 44, 7);

        auto verifyRenderOk = [](const KickRenderResult& res) {
            assert(res.buffer != nullptr);
            assert(!res.usedOnnxModel);
            assert(res.buffer->getNumChannels() == 2);
            const int n = res.buffer->getNumSamples();
            assert(n > 1000);
            const float* d = res.buffer->getReadPointer(0);
            float maxAbs = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                assert(std::isfinite(d[i]));
                maxAbs = std::max(maxAbs, std::abs(d[i]));
            }
            assert(maxAbs > 0.85f && maxAbs <= 0.97f);
            assert(std::abs(d[n - 1]) < 0.01f);
        };
        verifyRenderOk(rSnare);
        verifyRenderOk(rHat);
        verifyRenderOk(rOpen);
        verifyRenderOk(rTom);

        auto highRatio = [](const juce::AudioBuffer<float>& buf) {
            juce::IIRFilter hpf;
            hpf.setCoefficients(juce::IIRCoefficients::makeHighPass(44100.0, 2000.0, 0.707));
            const float* d = buf.getReadPointer(0);
            const int n = buf.getNumSamples();
            double totalSq = 0.0, hiSq = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double v = static_cast<double>(d[i]);
                const double h = static_cast<double>(hpf.processSingleSampleRaw(d[i]));
                totalSq += v * v;
                hiSq += h * h;
            }
            return std::sqrt(hiSq / std::max(1, n)) / std::max(1e-6, std::sqrt(totalSq / std::max(1, n)));
        };
        assert(highRatio(*rHat.buffer) > 0.65);
        assert(highRatio(*rSnare.buffer) > highRatio(*rTom.buffer));

        // Responsivite des sliders DSP sur V.1 Snare
        auto darkSnareDsp = snareDsp;
        darkSnareDsp.lowpassCutoffHz = 1800.0;
        const auto rDarkSnare = engine.renderFromDspParams("snare sec", "Trap / Hip-Hop", darkSnareDsp, false, 11, 1);
        double diff = 0.0;
        const int minN = std::min(rSnare.buffer->getNumSamples(), rDarkSnare.buffer->getNumSamples());
        for (int i = 0; i < minN; ++i)
            diff += std::abs(rSnare.buffer->getSample(0, i) - rDarkSnare.buffer->getSample(0, i));
        assert((diff / std::max(1, minN)) > 0.02);

        // Historique conserve soundType pour rappel A/B exact
        SampleHistoryStore hist;
        SampleHistoryEntry e1;
        e1.soundType = 1;
        e1.prompt = "snare punchy";
        e1.genre = "Trap / Hip-Hop";
        e1.dspParams = snareDsp;
        const uint64_t id1 = hist.push(std::move(e1));
        const auto loaded = hist.getById(id1);
        assert(loaded.has_value() && loaded->soundType == 1 && loaded->label.contains("snare_"));
    }

    // 9. Test FeedbackStore (étoiles 1..5 + WAV produit + JSONL demande/produit/note + append)
    {
        OnnxAudioEngine engine;
        const auto dsp = PromptConditioner::parsePromptToDsp("kick techno industriel sec", "Techno", 360, 8, 0);
        const auto res = engine.renderFromDspParams("kick techno industriel sec", "Techno", dsp, false, 7, 0);

        const auto tempFeedbackDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                         .getChildFile("oneshotforge_test_feedback_" + juce::String(juce::Time::getMillisecondCounter()));
        tempFeedbackDir.deleteRecursively();

        FeedbackSubmissionInput invalidInput;
        invalidInput.rating = 0;
        invalidInput.buffer = res.buffer;
        const auto invalidRes = FeedbackStore::submitFeedback(tempFeedbackDir, invalidInput);
        assert(!invalidRes.ok);

        FeedbackSubmissionInput in1;
        in1.rating = 5;
        in1.sampleUid = "ctest_fb_1";
        in1.soundType = 0;
        in1.prompt = "kick techno \"industriel\" sec\nsans click";
        in1.genre = "Techno";
        in1.dspParams = dsp;
        in1.aiBaselineDspParams = dsp;
        in1.dspParams.lowpassCutoffHz = 1200.0; // simulation ajustement utilisateur apres generation
        in1.peakDb = res.peakDb;
        in1.rmsDb = res.rmsDb;
        in1.usedOnnxModel = true;
        in1.modelName = "oneshot_kick_int8.onnx";
        in1.buffer = res.buffer;
        in1.rawOnnxMono.assign(1024, 0.25f);

        const auto out1 = FeedbackStore::submitFeedback(tempFeedbackDir, in1);
        assert(out1.ok);
        assert(out1.wavFile.existsAsFile() && out1.wavFile.getSize() > 1000);
        assert(out1.rawOnnxWavFile.existsAsFile() && out1.rawOnnxWavFile.getSize() > 100);
        assert(out1.jsonlFile.existsAsFile());

        FeedbackSubmissionInput in2 = in1;
        in2.rating = 2;
        in2.sampleUid = "ctest_fb_2";
        in2.soundType = 1;
        in2.rawOnnxMono.clear();
        const auto out2 = FeedbackStore::submitFeedback(tempFeedbackDir, in2);
        assert(out2.ok);

        juce::StringArray lines;
        out2.jsonlFile.readLines(lines);
        lines.removeEmptyStrings();
        assert(lines.size() == 2);

        const auto parsed1 = juce::JSON::parse(lines[0]);
        const auto parsed2 = juce::JSON::parse(lines[1]);
        assert(static_cast<int>(parsed1.getProperty("rating", 0)) == 5);
        assert(static_cast<int>(parsed2.getProperty("rating", 0)) == 2);
        assert(parsed1.getProperty("sound_type_name", "").toString() == "kick");
        assert(parsed2.getProperty("sound_type_name", "").toString() == "snare");
        assert(parsed1.getProperty("prompt", "").toString().contains("industriel"));
        assert(parsed1.getProperty("audio_file", "").toString() == "audio/ctest_fb_1.wav");
        assert(std::abs(static_cast<double>(parsed1.getProperty("dsp_params", juce::var()).getProperty("lowpass_cutoff_hz", 0.0)) - 1200.0) < 0.1);
        assert(static_cast<double>(parsed1.getProperty("ai_baseline_dsp_params", juce::var()).getProperty("lowpass_cutoff_hz", 0.0)) > 1200.0);

        tempFeedbackDir.deleteRecursively();
    }

    // 10. Test Random prompt generator, anti-repetition variationSeed & recalibration Hi-Hat/Snare/Tom
    {
        for (int st : { 0, 1, 2, 6, 7 })
        {
            const auto pA = PromptConditioner::generateRandomPrompt(st, 101);
            const auto pB = PromptConditioner::generateRandomPrompt(st, 202);
            assert(pA.length() > 16);
            assert(pB.length() > 16);
            assert(pA != pB);
        }

        OnnxAudioEngine engine;
        auto meanL1Diff = [](const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b) {
            const int n = std::min(a.getNumSamples(), b.getNumSamples());
            const float* pa = a.getReadPointer(0);
            const float* pb = b.getReadPointer(0);
            double acc = 0.0;
            for (int i = 0; i < n; ++i)
                acc += std::abs(pa[i] - pb[i]);
            return acc / std::max(1, n);
        };

        const auto kickDsp = PromptConditioner::parsePromptToDsp("kick techno sec", "Techno", 360, 0, 0);
        const auto k1 = engine.renderFromDspParams("kick techno sec", "Techno", kickDsp, false, 1, 0);
        const auto k2 = engine.renderFromDspParams("kick techno sec", "Techno", kickDsp, false, 2, 0);
        assert(meanL1Diff(*k1.buffer, *k2.buffer) > 0.005);

        const auto snareDsp = PromptConditioner::parsePromptToDsp("snare sec snappy", "Trap / Hip-Hop", 320, 0, 1);
        const auto s1 = engine.renderFromDspParams("snare sec snappy", "Trap / Hip-Hop", snareDsp, false, 1, 1);
        const auto s2 = engine.renderFromDspParams("snare sec snappy", "Trap / Hip-Hop", snareDsp, false, 2, 1);
        assert(meanL1Diff(*s1.buffer, *s2.buffer) > 0.02);

        const auto hatDsp = PromptConditioner::parsePromptToDsp("hihat court sec", "Techno", 260, 0, 2);
        const auto h1 = engine.renderFromDspParams("hihat court sec", "Techno", hatDsp, false, 1, 2);
        const float* hd = h1.buffer->getReadPointer(0);
        const int hn = h1.buffer->getNumSamples();
        const int headEnd = std::min(hn, static_cast<int>(0.040 * 44100.0));
        const int tailStart = std::min(hn, static_cast<int>(0.090 * 44100.0));
        double headSq = 0.0, tailSq = 0.0;
        for (int i = 0; i < headEnd; ++i)
            headSq += static_cast<double>(hd[i]) * hd[i];
        for (int i = tailStart; i < hn; ++i)
            tailSq += static_cast<double>(hd[i]) * hd[i];
        const double headRms = std::sqrt(headSq / std::max(1, headEnd));
        const double tailRms = std::sqrt(tailSq / std::max(1, hn - tailStart));
        assert(tailRms < headRms * 0.14);

        const auto openDsp = PromptConditioner::parsePromptToDsp("openhat organique", "House", 520, 0, 6);
        const auto o1 = engine.renderFromDspParams("openhat organique", "House", openDsp, false, 1, 6);
        const auto o2 = engine.renderFromDspParams("openhat organique", "House", openDsp, false, 2, 6);
        assert(meanL1Diff(*o1.buffer, *o2.buffer) > 0.02);

        const auto tomDsp = PromptConditioner::parsePromptToDsp("tom acoustique bois", "Rock / Acoustique", 420, 0, 7);
        const auto t1 = engine.renderFromDspParams("tom acoustique bois", "Rock / Acoustique", tomDsp, false, 1, 7);
        const auto t2 = engine.renderFromDspParams("tom acoustique bois", "Rock / Acoustique", tomDsp, false, 2, 7);
        assert(meanL1Diff(*t1.buffer, *t2.buffer) > 0.008);
    }

    // 11. Test V.2 Bass (soundType == 5 : slot 39, synthese SVF multi-couleurs, random prompt, diversite)
    {
        const auto bassVec = PromptConditioner::encodeConditioningVector(
            "bass reese sombre detuned techno", "Techno", 520, 41.20, nullptr, 5);
        assert(bassVec[39] == 1.0f);
        assert(bassVec[35] == 0.0f && bassVec[36] == 0.0f && bassVec[37] == 0.0f && bassVec[38] == 0.0f);

        const auto bassDsp = PromptConditioner::parsePromptToDsp(
            "bass acid 303 resonant mordante", "Techno", 480, 5, 5); // E1 = 41.20 Hz
        assert(bassDsp.suggestedFilename.startsWith("bass_"));
        assert(std::abs(bassDsp.endFreqHz - 41.20) < 0.01);

        const auto r1 = PromptConditioner::generateRandomPrompt(5, 11);
        const auto r2 = PromptConditioner::generateRandomPrompt(5, 22);
        assert(r1.length() > 16 && r2.length() > 16 && r1 != r2);

        OnnxAudioEngine engine;
        const auto b1 = engine.renderFromDspParams("bass reese", "Drum & Bass", bassDsp, false, 10, 5);
        const auto b2 = engine.renderFromDspParams("bass reese", "Drum & Bass", bassDsp, false, 20, 5);
        assert(b1.buffer != nullptr && !b1.usedOnnxModel);
        assert(b1.buffer->getNumChannels() == 2);
        const int bn = b1.buffer->getNumSamples();
        float maxAbs = 0.0f;
        double diff = 0.0;
        for (int i = 0; i < bn; ++i)
        {
            const float s1 = b1.buffer->getSample(0, i);
            const float s2 = b2.buffer->getSample(0, i);
            assert(std::isfinite(s1) && std::isfinite(s2));
            maxAbs = std::max(maxAbs, std::abs(s1));
            diff += std::abs(s1 - s2);
        }
        assert(maxAbs > 0.85f && maxAbs <= 0.97f);
        assert(std::abs(b1.buffer->getSample(0, bn - 1)) < 0.01f);
        assert((diff / std::max(1, bn)) > 0.005);

        // Sans modele multi-instruments charge, supportsSoundType(5) doit rester false
        assert(!engine.supportsSoundType(5));
    }

    // 12. Test Etape 40 : Formant-Shifter vocal, Prosodie melodique, Nommage intelligent & Batch Preference JSONL
    {
        OnnxAudioEngine engine;

        auto vocalBase = PromptConditioner::parsePromptToDsp("voix feminine claire", "Pop", 700, 0, 18);
        vocalBase.vocalText = "the cake is a lie";
        vocalBase.vocalGender = 0;
        vocalBase.vocalFormantShift = 0.0;
        vocalBase.vocalMelodyMode = 0;

        auto vocalDark = vocalBase;
        vocalDark.vocalFormantShift = -0.65;

        auto vocalBright = vocalBase;
        vocalBright.vocalFormantShift = 0.65;

        const auto vBase = engine.renderFromDspParams("voix feminine claire", "Pop", vocalBase, false, 42, 18);
        const auto vDark = engine.renderFromDspParams("voix feminine claire", "Pop", vocalDark, false, 42, 18);
        const auto vBright = engine.renderFromDspParams("voix feminine claire", "Pop", vocalBright, false, 42, 18);

        assert(vBase.buffer != nullptr && vDark.buffer != nullptr && vBright.buffer != nullptr);
        const int vn = std::min({ vBase.buffer->getNumSamples(),
                                  vDark.buffer->getNumSamples(),
                                  vBright.buffer->getNumSamples() });
        assert(vn > 2000);
        double diffDark = 0.0;
        double diffBright = 0.0;
        for (int i = 0; i < vn; ++i)
        {
            const float b = vBase.buffer->getSample(0, i);
            const float d = vDark.buffer->getSample(0, i);
            const float r = vBright.buffer->getSample(0, i);
            assert(std::isfinite(b) && std::isfinite(d) && std::isfinite(r));
            diffDark += std::abs(b - d);
            diffBright += std::abs(b - r);
        }
        assert((diffDark / std::max(1, vn)) > 0.005);
        assert((diffBright / std::max(1, vn)) > 0.005);

        // Prosodie melodique (0..5) sans NaN/Inf ni clipping
        for (int mode = 0; mode < 6; ++mode)
        {
            auto vm = vocalBase;
            vm.vocalMelodyMode = mode;
            const auto res = engine.renderFromDspParams("voix feminine claire", "Pop", vm, false, 77, 18);
            assert(res.buffer != nullptr);
            float maxAbs = 0.0f;
            for (int i = 0; i < res.buffer->getNumSamples(); ++i)
            {
                const float s = res.buffer->getSample(0, i);
                assert(std::isfinite(s));
                maxAbs = std::max(maxAbs, std::abs(s));
            }
            assert(maxAbs > 0.1f && maxAbs <= 0.99f);
        }

        // Nommage intelligent & assainissement contre path-traversal
        const auto formatted = PromptConditioner::formatExportFilename(
            "{cat}_{sound}_{genre}_{key}_{bpm}_{seed}",
            "Drums", "kick", "Trap / Hip-Hop", "F#1", 140, 12345);
        assert(formatted.contains("kick"));
        assert(formatted.contains("140"));
        assert(!formatted.contains("/"));
        assert(!formatted.contains(".."));

        const auto safeTrav = PromptConditioner::formatExportFilename(
            "../../etc/{sound}", "Drums", "snare", "Techno", "free", 120, 9);
        assert(!safeTrav.contains(".."));
        assert(!safeTrav.contains("/"));
        assert(!safeTrav.contains("\\"));

        // Enregistrement Batch Preference JSONL (A/B/C/D)
        const auto tempBatchDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                      .getChildFile("oneshotforge_test_batch_" + juce::String(juce::Time::getMillisecondCounter()));
        tempBatchDir.deleteRecursively();

        BatchPreferenceInput bp;
        bp.batchId = "batch_test_1";
        bp.soundType = 18;
        bp.category = "vocals";
        bp.prompt = "female clear voice";
        bp.vocalText = "the cake is a lie";
        bp.vocalGender = 0;
        bp.vocalFormantShift = 0.25;
        bp.vocalMelodyMode = 4;
        bp.genre = "Trap / Hip-Hop";
        bp.lockedKeyIndex = 6;
        bp.chosenIndex = 2; // C
        bp.candidateSeeds = { 101, 102, 103, 104 };
        bp.candidatePeakDb = { -0.4f, -0.4f, -0.4f, -0.4f };
        bp.candidateRmsDb = { -11.0f, -10.5f, -10.2f, -12.0f };
        bp.chosenDspParams = vocalBase;

        const auto bpRes = FeedbackStore::recordBatchPreference(tempBatchDir, bp);
        assert(bpRes.ok);
        assert(bpRes.jsonlFile.existsAsFile());
        juce::StringArray bpLines;
        bpRes.jsonlFile.readLines(bpLines);
        bpLines.removeEmptyStrings();
        assert(bpLines.size() == 1);
        const auto parsedBp = juce::JSON::parse(bpLines[0]);
        assert(static_cast<int>(parsedBp.getProperty("chosen_index", -1)) == 2);
        assert(static_cast<int>(parsedBp.getProperty("chosen_seed", 0)) == 103);
        const auto* rejected = parsedBp.getProperty("rejected_seeds", juce::var()).getArray();
        assert(rejected != nullptr && rejected->size() == 3);
        tempBatchDir.deleteRecursively();
    }

    // Test 13 : Extension V4 (20 nouveaux instruments/vocals + 16 nouveaux SFX, IDs 24..59)
    {
        OnnxAudioEngine engine;
        auto meanL1Diff = [](const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b) {
            const int count = std::min(a.getNumSamples(), b.getNumSamples());
            if (count <= 0) return 0.0;
            double sum = 0.0;
            for (int i = 0; i < count; ++i)
                sum += std::abs(static_cast<double>(a.getSample(0, i)) - static_cast<double>(b.getSample(0, i)));
            return sum / static_cast<double>(count);
        };

        for (int st = 24; st <= 59; ++st)
        {
            const auto rp1 = PromptConditioner::generateRandomPrompt(st, static_cast<uint64_t>(st * 31 + 1));
            assert(rp1.isNotEmpty());
            const auto pA = PromptConditioner::parsePromptToDsp(rp1, "Techno", 1200, 0, st);
            const auto rA = engine.renderFromDspParams(rp1, "Techno", pA, false, 11, st);
            assert(rA.buffer != nullptr && rA.buffer->getNumChannels() == 2);
            assert(rA.buffer->getNumSamples() > 100);
            float peak = 0.0f;
            for (int i = 0; i < rA.buffer->getNumSamples(); ++i)
            {
                const float l = rA.buffer->getSample(0, i);
                const float r = rA.buffer->getSample(1, i);
                assert(std::isfinite(l) && std::isfinite(r));
                peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
            }
            assert(peak > 0.25f && peak <= 1.0f);
            // Spatial SFX / stereo instruments must actually produce distinct L/R channels when not prompted mono
            if (st == 31 || st == 40 || st == 43 || st == 47 || st == 58 || st == 59)
            {
                const juce::String widePrompt = "large stereo ambiance spacieux";
                const auto pW = PromptConditioner::parsePromptToDsp(widePrompt, "Techno", 1200, 0, st);
                const auto rW = engine.renderFromDspParams(widePrompt, "Techno", pW, false, 11, st);
                float wDiff = 0.0f;
                for (int i = 0; i < rW.buffer->getNumSamples(); ++i)
                    wDiff += std::abs(rW.buffer->getSample(0, i) - rW.buffer->getSample(1, i));
                assert(wDiff / static_cast<float>(rW.buffer->getNumSamples()) > 0.005f);
            }

            const auto cond = PromptConditioner::encodeConditioningVector(rp1, "Techno", 1200, 0.0, nullptr, st);
            assert(cond[40] > 0.0f && cond[40] <= 1.0f);
        }

        // Verify prompt responsiveness across distinct archetypes (Clap 808 vs crowd, Reese UKG vs neuro)
        const auto clap808 = PromptConditioner::parsePromptToDsp("clap 808 trap sec", "Trap / Hip-Hop", 340, 0, 24);
        const auto clapCrowd = PromptConditioner::parsePromptToDsp("clap foule stadium enorme reverb", "Trap / Hip-Hop", 340, 0, 24);
        const auto rC1 = engine.renderFromDspParams("clap 808 trap sec", "Trap / Hip-Hop", clap808, false, 1, 24);
        const auto rC2 = engine.renderFromDspParams("clap foule stadium enorme reverb", "Trap / Hip-Hop", clapCrowd, false, 1, 24);
        assert(meanL1Diff(*rC1.buffer, *rC2.buffer) > 0.04f);

        const auto reeseWarm = PromptConditioner::parsePromptToDsp("reese ukg chaude douce", "Drum & Bass", 1200, 0, 31);
        const auto reeseNeuro = PromptConditioner::parsePromptToDsp("reese neuro notch phaser agressif", "Drum & Bass", 1200, 0, 31);
        const auto rR1 = engine.renderFromDspParams("reese ukg chaude douce", "Drum & Bass", reeseWarm, false, 1, 31);
        const auto rR2 = engine.renderFromDspParams("reese neuro notch phaser agressif", "Drum & Bass", reeseNeuro, false, 1, 31);
        assert(meanL1Diff(*rR1.buffer, *rR2.buffer) > 0.04f);

        // Verify random prompt uniqueness across 12 distinct seeds
        const int diversityTypes[] = { 0, 4, 12, 23, 24, 31, 43, 45 };
        for (int st : diversityTypes)
        {
            std::set<juce::String> uniquePrompts;
            for (int k = 0; k < 12; ++k)
                uniquePrompts.insert(PromptConditioner::generateRandomPrompt(st, static_cast<uint64_t>(st * 997 + k * 7919 + 13)));
            assert(uniquePrompts.size() >= 10);
        }

        // Verify vocal_chop (43) human archetype separation
        const auto vcChoir = PromptConditioner::parsePromptToDsp("choeur angelique aah femme", "Pop", 1200, 0, 43);
        const auto vcTrap = PromptConditioner::parsePromptToDsp("trap ooh homme glide", "Trap / Hip-Hop", 1200, 0, 43);
        const auto vcSlice = PromptConditioner::parsePromptToDsp("vocal chop stutter eeh pop", "EDM / Big Room", 1200, 0, 43);
        const auto rV1 = engine.renderFromDspParams("choeur angelique aah femme", "Pop", vcChoir, false, 7, 43);
        const auto rV2 = engine.renderFromDspParams("trap ooh homme glide", "Trap / Hip-Hop", vcTrap, false, 7, 43);
        const auto rV3 = engine.renderFromDspParams("vocal chop stutter eeh pop", "EDM / Big Room", vcSlice, false, 7, 43);
        assert(meanL1Diff(*rV1.buffer, *rV2.buffer) > 0.04f);
        assert(meanL1Diff(*rV1.buffer, *rV3.buffer) > 0.04f);
        assert(meanL1Diff(*rV2.buffer, *rV3.buffer) > 0.04f);

        // Verify universal PromptMods impact on rhodes (40): dry/mono/dark vs bright/wide/reverb/echo, plus reverse
        const auto rhDry = PromptConditioner::parsePromptToDsp("sec sombre mono court", "Boom Bap / Lo-Fi", 1100, 0, 40);
        const auto rhWet = PromptConditioner::parsePromptToDsp("brillant cathedrale reverb echo large", "Boom Bap / Lo-Fi", 1100, 0, 40);
        const auto rhRev = PromptConditioner::parsePromptToDsp("sec sombre mono court reverse", "Boom Bap / Lo-Fi", 1100, 0, 40);
        const auto rH1 = engine.renderFromDspParams("sec sombre mono court", "Boom Bap / Lo-Fi", rhDry, false, 3, 40);
        const auto rH2 = engine.renderFromDspParams("brillant cathedrale reverb echo large", "Boom Bap / Lo-Fi", rhWet, false, 3, 40);
        const auto rH3 = engine.renderFromDspParams("sec sombre mono court reverse", "Boom Bap / Lo-Fi", rhRev, false, 3, 40);
        assert(meanL1Diff(*rH1.buffer, *rH2.buffer) > 0.04f);
        assert(meanL1Diff(*rH1.buffer, *rH3.buffer) > 0.04f);

        float monoLrDiff = 0.0f;
        for (int i = 0; i < rH1.buffer->getNumSamples(); ++i)
            monoLrDiff += std::abs(rH1.buffer->getSample(0, i) - rH1.buffer->getSample(1, i));
        assert(monoLrDiff / static_cast<float>(rH1.buffer->getNumSamples()) < 0.002f);

        float wideLrDiff = 0.0f;
        for (int i = 0; i < rH2.buffer->getNumSamples(); ++i)
            wideLrDiff += std::abs(rH2.buffer->getSample(0, i) - rH2.buffer->getSample(1, i));
        assert(wideLrDiff / static_cast<float>(rH2.buffer->getNumSamples()) > 0.005f);
    }

    // Test 14 : AudioPostChain (DC offset, auto-trim zero-cross, fades, ADSR, OS 1x/2x/4x, limiter, sync, FFT)
    {
        constexpr double sr = 44100.0;
        constexpr int totalLen = 22050; // 500 ms
        juce::AudioBuffer<float> testBuf(2, totalLen);
        testBuf.clear();

        // Inject 100 ms leading silence, DC-biased 180 Hz sine, and 100 ms trailing silence
        for (int i = 4410; i < 17640; ++i)
        {
            const float s = 0.25f + 0.55f * std::sin(2.0f * juce::MathConstants<float>::pi * 180.0f * static_cast<float>(i) / static_cast<float>(sr));
            testBuf.setSample(0, i, s);
            testBuf.setSample(1, i, s * 0.9f);
        }

        // Tempo sync timing math
        assert(std::abs(AudioPostChain::computeTempoSyncMs(1, 120.0f) - 125.0f) < 0.1f);
        assert(std::abs(AudioPostChain::computeTempoSyncMs(2, 120.0f) - 250.0f) < 0.1f);
        assert(std::abs(AudioPostChain::computeTempoSyncMs(3, 120.0f) - 500.0f) < 0.1f);
        assert(std::abs(AudioPostChain::computeTempoSyncMs(5, 120.0f) - 2000.0f) < 0.1f);

        // ADSR curve monotonicity & separation (Exp < Lin < Log at midpoint)
        const float cExp = AudioPostChain::evalAdsrCurve(0.5f, 0);
        const float cLin = AudioPostChain::evalAdsrCurve(0.5f, 1);
        const float cLog = AudioPostChain::evalAdsrCurve(0.5f, 2);
        assert(cExp < cLin && cLin < cLog);

        // Auto-trim + zero-crossing snap should cut leading/trailing silence cleanly
        float trimS = 0.0f, trimE = 1.0f;
        AudioPostChain::detectAutoTrimBounds(testBuf, true, trimS, trimE, -52.0f);
        assert(trimS > 0.15f && trimS < 0.25f);
        assert(trimE > 0.75f && trimE < 0.85f);

        // Verify DC offset removal, fades, ADSR, oversampling 1x/2x/4x & calibrated ceilings
        const float ceilings[] = { -0.1f, -0.3f, -1.0f };
        const int osFactors[] = { 1, 2, 4 };
        for (int idx = 0; idx < 3; ++idx)
        {
            PostChainParams pc;
            pc.autoTrimSilence = true;
            pc.zeroCrossSnap = true;
            pc.fadeInMs = 3.0f;
            pc.fadeOutMs = 6.0f;
            pc.adsrEnabled = true;
            pc.adsrAttackMs = 8.0f;
            pc.adsrDecayMs = 120.0f;
            pc.adsrSustain = 0.65f;
            pc.adsrReleaseMs = 90.0f;
            pc.adsrCurveMode = idx;
            pc.oversamplingFactor = osFactors[idx];
            pc.clipperDrive = 0.65f;
            pc.limiterCeilingDb = ceilings[idx];
            pc.limiterHardClip = (idx == 2);

            PostChainMetrics metrics;
            const auto out = AudioPostChain::process(testBuf, sr, false, -0.1f, true, pc, metrics);
            assert(out != nullptr && out->getNumSamples() > 1000);
            assert(metrics.dcOffsetBefore > 0.05f);
            assert(metrics.dcOffsetAfter < 0.03f);
            assert(metrics.gainReductionDb > 0.0f);
            assert(metrics.trimmedMs > 200.0f && metrics.trimmedMs < 400.0f);

            const float ceilLin = std::pow(10.0f, ceilings[idx] / 20.0f);
            for (int i = 0; i < out->getNumSamples(); ++i)
            {
                const float l = out->getSample(0, i);
                const float r = out->getSample(1, i);
                assert(std::isfinite(l) && std::isfinite(r));
                assert(std::abs(l) <= ceilLin + 0.005f);
                assert(std::abs(r) <= ceilLin + 0.005f);
            }

            // 64-bin FFT spectrum must show energy near 180 Hz
            std::array<float, AudioPostChain::kSpectrumBins> bins {};
            AudioPostChain::computeSpectrumBins(*out, sr, bins);
            float maxBin = 0.0f;
            for (float b : bins)
            {
                assert(std::isfinite(b) && b >= 0.0f && b <= 1.0f);
                maxBin = std::max(maxBin, b);
            }
            assert(maxBin > 0.35f);
        }
    }

    std::cout << "OneShotForge C++ EngineTests OK\n";
    return 0;
}
