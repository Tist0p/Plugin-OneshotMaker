#include "FeedbackStore.h"
#include <algorithm>
#include <cmath>

juce::File FeedbackStore::getDefaultFeedbackDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("OneShotForge")
        .getChildFile("feedback");
}

juce::String FeedbackStore::soundTypeToName(int soundType)
{
    switch (soundType)
    {
        case 0: return "kick";
        case 1: return "snare";
        case 2: return "hihat";
        case 3: return "synth";
        case 4: return "vocal";
        case 5: return "bass";
        case 6: return "openhat";
        case 7: return "tom";
        case 8: return "bell";
        case 9: return "flute";
        case 10: return "harp";
        case 11: return "violin";
        case 12: return "piano";
        case 13: return "guitar";
        case 14: return "accordion";
        case 15: return "riser";
        case 16: return "trumpet";
        case 17: return "noise_texture";
        case 18: return "synth_pad";
        case 19: return "synth_stab";
        case 20: return "synth_acid";
        case 21: return "synth_brass";
        case 22: return "pluck";
        case 23: return "vocal_fr";
        case 24: return "clap";
        case 25: return "shaker";
        case 26: return "crash";
        case 27: return "ride";
        case 28: return "cowbell";
        case 29: return "sub_808";
        case 30: return "spinz_808";
        case 31: return "reese_bass";
        case 32: return "upright_bass";
        case 33: return "fm_growl";
        case 34: return "koto";
        case 35: return "banjo";
        case 36: return "cello";
        case 37: return "saxophone";
        case 38: return "pan_flute";
        case 39: return "ocarina";
        case 40: return "rhodes";
        case 41: return "marimba";
        case 42: return "vibraphone";
        case 43: return "vocal_chop";
        case 44: return "downlifter";
        case 45: return "impact";
        case 46: return "sub_drop";
        case 47: return "whoosh";
        case 48: return "braam";
        case 49: return "glitch";
        case 50: return "laser";
        case 51: return "tape_stop";
        case 52: return "vinyl_crackle";
        case 53: return "ambience";
        case 54: return "alarm";
        case 55: return "radio_static";
        case 56: return "camera_shutter";
        case 57: return "heartbeat";
        case 58: return "thunder";
        case 59: return "rain";
        default: return "kick";
    }
}

juce::String FeedbackStore::tailShapeToName(TailShape shape)
{
    switch (shape)
    {
        case TailShape::Tight: return "tight";
        case TailShape::Round: return "round";
        case TailShape::Boomy: return "boomy";
        case TailShape::Gated: return "gated";
        default: return "tight";
    }
}

juce::String FeedbackStore::sanitizeSlug(const juce::String& raw)
{
    juce::String cleaned;
    const juce::String trimmed = raw.trim();
    for (int i = 0; i < trimmed.length() && cleaned.length() < 48; ++i)
    {
        const juce::juce_wchar ch = trimmed[i];
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')
            || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')
        {
            cleaned << ch;
        }
        else if (ch == ' ' || ch == '.')
        {
            cleaned << '_';
        }
    }
    return cleaned.isNotEmpty() ? cleaned : "oneshot";
}

bool FeedbackStore::writeWav24(const juce::AudioBuffer<float>& buffer, const juce::File& targetFile, double sampleRate)
{
    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return false;

    targetFile.getParentDirectory().createDirectory();
    targetFile.deleteFile();

    std::unique_ptr<juce::FileOutputStream> stream(targetFile.createOutputStream());
    if (!stream || !stream->openedOk())
        return false;

    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::AudioFormatWriter> writer(
        wavFormat.createWriterFor(stream.get(),
                                  sampleRate,
                                  static_cast<unsigned int>(buffer.getNumChannels()),
                                  24,
                                  {},
                                  0));
    if (!writer)
        return false;

    stream.release();
    return writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
}

juce::DynamicObject::Ptr FeedbackStore::dspParamsToObject(const KickDspParams& p)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("duration_ms", p.durationMs);
    obj->setProperty("locked_key_index", p.lockedKeyIndex);
    obj->setProperty("start_freq_hz", p.startFreqHz);
    obj->setProperty("end_freq_hz", p.endFreqHz);
    obj->setProperty("pitch_decay_ms", p.pitchDecayMs);
    obj->setProperty("body_decay_ms", p.bodyDecayMs);
    obj->setProperty("transient_click_gain", p.transientClickGain);
    obj->setProperty("transient_tone_hz", p.transientToneHz);
    obj->setProperty("drive_amount", p.driveAmount);
    obj->setProperty("sub_harmonic_boost", p.subHarmonicBoost);
    obj->setProperty("lowpass_cutoff_hz", p.lowpassCutoffHz);
    obj->setProperty("punch_boost_db", p.punchBoostDb);
    obj->setProperty("tail_shape", tailShapeToName(p.tailShape));
    obj->setProperty("vocal_gender", p.vocalGender == 1 ? "male" : "female");
    obj->setProperty("vocal_formant_shift", p.vocalFormantShift);
    obj->setProperty("vocal_melody_mode", p.vocalMelodyMode);
    return obj;
}

FeedbackSubmissionResult FeedbackStore::submitFeedback(const juce::File& baseDir,
                                                       const FeedbackSubmissionInput& input)
{
    FeedbackSubmissionResult res;

    if (input.rating < 1 || input.rating > 5)
    {
        res.message = "Note invalide (1 a 5 etoiles requises)";
        return res;
    }
    if (!input.buffer || input.buffer->getNumSamples() <= 0)
    {
        res.message = "Aucun sample audio actif a evaluer";
        return res;
    }

    const juce::File audioDir = baseDir.getChildFile("audio");
    if (!baseDir.createDirectory() || !audioDir.createDirectory())
    {
        res.message = "Impossible de creer le dossier feedback : " + baseDir.getFullPathName();
        return res;
    }

    const auto now = juce::Time::getCurrentTime();
    const juce::String uidBase = input.sampleUid.isNotEmpty()
        ? sanitizeSlug(input.sampleUid)
        : ("vst3_" + juce::String(now.toMilliseconds()) + "_" + sanitizeSlug(input.dspParams.suggestedFilename));

    const juce::File wavFile = audioDir.getChildFile(uidBase + ".wav");
    if (!writeWav24(*input.buffer, wavFile, 44100.0))
    {
        res.message = "Echec ecriture WAV feedback : " + wavFile.getFileName();
        return res;
    }

    juce::File rawWavFile;
    if (!input.rawOnnxMono.empty())
    {
        juce::AudioBuffer<float> rawBuf(1, static_cast<int>(input.rawOnnxMono.size()));
        rawBuf.copyFrom(0, 0, input.rawOnnxMono.data(), static_cast<int>(input.rawOnnxMono.size()));
        const juce::File candidateRaw = audioDir.getChildFile(uidBase + "_raw_onnx.wav");
        if (writeWav24(rawBuf, candidateRaw, 44100.0))
            rawWavFile = candidateRaw;
    }

    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty("id", uidBase);
    root->setProperty("timestamp", now.toISO8601(true));
    root->setProperty("source", "vst3");
    root->setProperty("rating", input.rating);
    root->setProperty("rating_norm", static_cast<double>(input.rating - 1) / 4.0);
    root->setProperty("prompt", input.prompt);
    root->setProperty("genre", input.genre);
    root->setProperty("sound_type", input.soundType);
    root->setProperty("sound_type_name", soundTypeToName(input.soundType));
    root->setProperty("duration_ms", input.dspParams.durationMs);
    root->setProperty("locked_key_index", input.dspParams.lockedKeyIndex);
    root->setProperty("sub_hz", input.dspParams.endFreqHz);
    root->setProperty("file", wavFile.getFullPathName());
    root->setProperty("audio_file", "audio/" + wavFile.getFileName());
    root->setProperty("raw_onnx_file", rawWavFile.existsAsFile() ? ("audio/" + rawWavFile.getFileName()) : "");
    root->setProperty("peak_db", static_cast<double>(input.peakDb));
    root->setProperty("rms_db", static_cast<double>(input.rmsDb));
    root->setProperty("used_onnx", input.usedOnnxModel);
    root->setProperty("model_name", input.modelName);
    root->setProperty("dsp_params", juce::var(dspParamsToObject(input.dspParams).get()));
    root->setProperty("ai_baseline_dsp_params", juce::var(dspParamsToObject(input.aiBaselineDspParams).get()));

    const juce::String jsonLine = juce::JSON::toString(juce::var(root.get()), true) + "\n";
    const juce::File jsonlFile = baseDir.getChildFile("feedback.jsonl");

    if (!jsonlFile.appendText(jsonLine, false, false, nullptr))
    {
        res.message = "Erreur ecriture JSONL feedback : " + jsonlFile.getFullPathName();
        return res;
    }

    res.ok = true;
    res.wavFile = wavFile;
    res.rawOnnxWavFile = rawWavFile;
    res.jsonlFile = jsonlFile;
    res.message = "Feedback " + juce::String(input.rating) + "/5 enregistre (" + wavFile.getFileName() + ")";
    return res;
}

BatchPreferenceResult FeedbackStore::recordBatchPreference(const juce::File& baseDir,
                                                           const BatchPreferenceInput& input)
{
    BatchPreferenceResult res;
    if (input.chosenIndex < 0 || input.chosenIndex > 3)
    {
        res.message = "Index batch invalide (0..3 attendu)";
        return res;
    }
    if (!baseDir.createDirectory())
    {
        res.message = "Impossible de creer le dossier feedback : " + baseDir.getFullPathName();
        return res;
    }

    static constexpr const char* kLabels[4] = { "A", "B", "C", "D" };
    const auto now = juce::Time::getCurrentTime();
    const juce::String batchId = input.batchId.isNotEmpty()
        ? sanitizeSlug(input.batchId)
        : ("batch_" + juce::String(now.toMilliseconds()));
    const juce::String chosenLabel(kLabels[input.chosenIndex]);

    juce::Array<juce::var> candidatesArr;
    juce::Array<juce::var> rejectedArr;
    uint64_t chosenSeed = 0;

    for (size_t i = 0; i < input.candidateSeeds.size() && i < 4; ++i)
    {
        const uint64_t seed = input.candidateSeeds[i];
        auto* cObj = new juce::DynamicObject();
        cObj->setProperty("label", juce::String(kLabels[i]));
        cObj->setProperty("seed", static_cast<juce::int64>(seed));
        cObj->setProperty("peak_db", i < input.candidatePeakDb.size() ? static_cast<double>(input.candidatePeakDb[i]) : -0.1);
        cObj->setProperty("rms_db", i < input.candidateRmsDb.size() ? static_cast<double>(input.candidateRmsDb[i]) : -10.0);
        candidatesArr.add(juce::var(cObj));

        if (static_cast<int>(i) == input.chosenIndex)
            chosenSeed = seed;
        else
            rejectedArr.add(static_cast<juce::int64>(seed));
    }

    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty("id", batchId + "_" + chosenLabel);
    root->setProperty("batch_id", batchId);
    root->setProperty("timestamp", now.toISO8601(true));
    root->setProperty("source", "vst3_batch_abcd");
    root->setProperty("category", input.category);
    root->setProperty("sound_type", input.soundType);
    root->setProperty("sound_type_name", soundTypeToName(input.soundType));
    root->setProperty("genre", input.genre);
    root->setProperty("locked_key_index", input.lockedKeyIndex);
    root->setProperty("prompt", input.prompt);
    if (input.vocalText.isNotEmpty())
        root->setProperty("vocal_text", input.vocalText);
    root->setProperty("vocal_gender", input.vocalGender == 1 ? "male" : "female");
    root->setProperty("vocal_formant_shift", input.vocalFormantShift);
    root->setProperty("vocal_melody_mode", input.vocalMelodyMode);
    root->setProperty("chosen_index", input.chosenIndex);
    root->setProperty("chosen_label", chosenLabel);
    root->setProperty("chosen_seed", static_cast<juce::int64>(chosenSeed));
    root->setProperty("rejected_seeds", rejectedArr);
    root->setProperty("candidates", candidatesArr);
    root->setProperty("dsp_params", juce::var(dspParamsToObject(input.chosenDspParams).get()));

    const juce::String jsonLine = juce::JSON::toString(juce::var(root.get()), true) + "\n";
    const juce::File jsonlFile = baseDir.getChildFile("batch_preferences.jsonl");
    if (!jsonlFile.appendText(jsonLine, false, false, nullptr))
    {
        res.message = "Erreur ecriture batch_preferences.jsonl";
        return res;
    }

    res.ok = true;
    res.jsonlFile = jsonlFile;
    res.message = "Prise " + chosenLabel + " memorisee (batch_preferences.jsonl)";
    return res;
}
