/**
 * @file fstts.h
 * @brief Firestorm Text-to-Speech Manager - Runtime Dynamic Loading
 *
 * $LicenseInfo:firstyear=2025&license=viewerlgpl$
 * Firestorm Viewer Source Code
 * Copyright (C) 2025, Firestorm Project
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 * $/LicenseInfo$
 */

#ifndef FS_TTS_H
#define FS_TTS_H

#include "llsingleton.h"
#include "llsd.h"
#include <string>
#include <vector>
#include <queue>
#include <mutex>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <functional>

// Forward declaration
namespace llwebrtc
{
    class LLWebRTCTTSInterface;
}

/**
 * @class FSTTS
 * @brief Singleton manager for Text-to-Speech functionality
 *
 * This class provides text-to-speech capabilities for the Firestorm viewer.
 * It dynamically loads eSpeak NG at runtime if installed on the system,
 * avoiding GPL license contamination.
 *
 * The TTS engine is loaded at runtime using dlopen/LoadLibrary, so:
 * - No compile-time linking to GPL code
 * - Users must install eSpeak NG separately on their system
 * - The viewer works fine without TTS if eSpeak is not installed
 *
 * Usage:
 *   if (FSTTS::instance().init()) {
 *       FSTTS::instance().speak("Hello, Second Life!");
 *   }
 */
class FSTTS : public LLSingleton<FSTTS>
{
    LLSINGLETON(FSTTS);
    LOG_CLASS(FSTTS);
    ~FSTTS();

public:
    // Voice options
    enum class Voice
    {
        DEFAULT,
        MALE1,
        MALE2,
        MALE3,
        FEMALE1,
        FEMALE2,
        FEMALE3
    };

    // TTS output mode
    enum class OutputMode
    {
        LOCAL_ONLY,      // Play through local speakers only
        VOICE_ONLY,      // Send through voice chat only
        BOTH             // Both local and voice
    };

    /**
     * Initialize the TTS engine by dynamically loading eSpeak NG
     * @return true if eSpeak NG was found and loaded successfully
     */
    bool init();

    /**
     * Shutdown the TTS engine and cleanup resources
     */
    void shutdown();

    /**
     * Check if TTS is available (eSpeak NG loaded successfully)
     * @return true if TTS can be used
     */
    bool isAvailable() const { return mInitialized && mLibraryLoaded; }

    /**
     * Get a human-readable status message about TTS availability
     */
    std::string getStatusMessage() const;

    /**
     * Speak text locally (accessibility)
     * @param text The text to speak
     * @param interrupt If true, stop current speech and speak this immediately
     */
    void speakLocal(const std::string& text, bool interrupt = false);

    /**
     * Speak text through voice chat (others will hear)
     * @param text The text to speak
     * @param interrupt If true, stop current speech and speak this immediately
     */
    void speakToVoice(const std::string& text, bool interrupt = false);

    /**
     * Speak text with specified output mode
     * @param text The text to speak
     * @param mode Output mode (local, voice, or both)
     * @param interrupt If true, stop current speech and speak this immediately
     */
    void speak(const std::string& text, OutputMode mode = OutputMode::LOCAL_ONLY, bool interrupt = false);

    /**
     * Stop any current speech
     */
    void stop();

    /**
     * Check if TTS is currently speaking
     * @return true if speech is in progress
     */
    bool isSpeaking() const;

    // Configuration
    void setVoice(Voice voice);
    Voice getVoice() const { return mCurrentVoice; }

    void setRate(int rate);  // Words per minute (80-450, default 175)
    int getRate() const { return mRate; }

    void setPitch(int pitch);  // Pitch (0-99, default 50)
    int getPitch() const { return mPitch; }

    void setVolume(float volume);  // Volume (0.0-1.0)
    float getVolume() const { return mVolume; }

    void setLanguage(const std::string& language);  // e.g., "en", "es", "fr"
    std::string getLanguage() const { return mLanguage; }

    /**
     * Set custom path to eSpeak NG library
     * Call before init() to use a non-standard location
     */
    void setLibraryPath(const std::string& path);
    std::string getLibraryPath() const { return mLibraryPath; }

    /**
     * Get default library search paths for the current platform
     */
    static std::vector<std::string> getDefaultLibraryPaths();

    /**
     * Get list of available voices (only valid after init())
     * @return LLSD array of voice information
     */
    LLSD getAvailableVoices() const;

    /**
     * Get list of available languages (only valid after init())
     * @return LLSD array of language codes
     */
    LLSD getAvailableLanguages() const;

private:
    // Speech request structure
    struct SpeechRequest
    {
        std::string text;
        OutputMode mode;
        bool interrupt;
    };

    // Dynamic library loading
    bool loadLibrary();
    void unloadLibrary();
    bool loadSymbols();

    // Worker thread function
    void workerThread();

    // Process a single speech request
    void processSpeechRequest(const SpeechRequest& request);

    // Generate PCM audio from text using eSpeak
    bool generateAudio(const std::string& text, std::vector<int16_t>& outSamples, int& outSampleRate);

    // Resample audio to 48kHz for WebRTC
    void resampleTo48kHz(const std::vector<int16_t>& input, int inputRate, 
                         std::vector<int16_t>& output);

    // Send audio to WebRTC voice system
    void sendToVoice(const std::vector<int16_t>& samples);

    // Play audio locally
    void playLocal(const std::vector<int16_t>& samples, int sampleRate);

    // Map Voice enum to eSpeak voice name
    std::string voiceToEspeakName(Voice voice) const;

    // Member variables
    std::atomic<bool> mInitialized{false};
    std::atomic<bool> mLibraryLoaded{false};
    std::atomic<bool> mShuttingDown{false};
    std::atomic<bool> mSpeaking{false};

    // Library handle
    void* mLibraryHandle{nullptr};
    std::string mLibraryPath;
    std::string mStatusMessage;

    // Configuration
    Voice mCurrentVoice{Voice::DEFAULT};
    int mRate{175};      // Words per minute
    int mPitch{50};      // Pitch 0-99
    float mVolume{1.0f}; // Volume 0.0-1.0
    std::string mLanguage{"en"};
    int mSampleRate{22050}; // eSpeak's output sample rate

    // Thread synchronization
    std::mutex mQueueMutex;
    std::condition_variable mQueueCondition;
    std::queue<SpeechRequest> mSpeechQueue;
    std::thread mWorkerThread;

    // WebRTC TTS interface (for voice injection)
    llwebrtc::LLWebRTCTTSInterface* mTTSInterface{nullptr};

    // ========================================
    // eSpeak NG function pointers (loaded dynamically)
    // ========================================
    
    // espeak_Initialize
    using espeak_Initialize_t = int (*)(int output_type, int buflength, const char* path, int options);
    espeak_Initialize_t p_espeak_Initialize{nullptr};

    // espeak_Terminate
    using espeak_Terminate_t = int (*)();
    espeak_Terminate_t p_espeak_Terminate{nullptr};

    // espeak_Synth
    using espeak_Synth_t = int (*)(const void* text, size_t size, unsigned int position,
                                    int position_type, unsigned int end_position,
                                    unsigned int flags, unsigned int* unique_identifier,
                                    void* user_data);
    espeak_Synth_t p_espeak_Synth{nullptr};

    // espeak_Synchronize
    using espeak_Synchronize_t = int (*)();
    espeak_Synchronize_t p_espeak_Synchronize{nullptr};

    // espeak_Cancel
    using espeak_Cancel_t = int (*)();
    espeak_Cancel_t p_espeak_Cancel{nullptr};

    // espeak_SetSynthCallback
    using espeak_callback_t = int (*)(short*, int, void*);
    using espeak_SetSynthCallback_t = void (*)(espeak_callback_t);
    espeak_SetSynthCallback_t p_espeak_SetSynthCallback{nullptr};

    // espeak_SetParameter
    using espeak_SetParameter_t = int (*)(int parameter, int value, int relative);
    espeak_SetParameter_t p_espeak_SetParameter{nullptr};

    // espeak_SetVoiceByName
    using espeak_SetVoiceByName_t = int (*)(const char* name);
    espeak_SetVoiceByName_t p_espeak_SetVoiceByName{nullptr};

    // espeak_ListVoices
    using espeak_VOICE = struct {
        const char* name;
        const char* languages;
        const char* identifier;
        unsigned char gender;
        unsigned char age;
        unsigned char variant;
        unsigned char xx1;
        int score;
        void* spare;
    };
    using espeak_ListVoices_t = const espeak_VOICE** (*)(espeak_VOICE* voice_spec);
    espeak_ListVoices_t p_espeak_ListVoices{nullptr};

    // eSpeak constants (duplicated here to avoid header dependency)
    static constexpr int AUDIO_OUTPUT_SYNCHRONOUS = 0x02;
    static constexpr int AUDIO_OUTPUT_RETRIEVAL = 0x03;
    static constexpr int espeakCHARS_UTF8 = 1;
    static constexpr int espeakENDPAUSE = 0x1000;
    static constexpr int espeakRATE = 1;
    static constexpr int espeakPITCH = 3;
    static constexpr int espeakVOLUME = 2;
    static constexpr int espeakINITIALIZE_DONT_EXIT = 0x8000;
    static constexpr int POS_CHARACTER = 1;
};

#endif // FS_TTS_H
