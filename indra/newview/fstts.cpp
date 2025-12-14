/**
 * @file fstts.cpp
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

#include "llviewerprecompiledheaders.h"
#include "fstts.h"
#include "lldir.h"
#include "llerror.h"
#include "llviewercontrol.h"
#include <set>

// Platform-specific dynamic loading
#if LL_WINDOWS
    #include <windows.h>
    #define LOAD_LIBRARY(path) LoadLibraryA(path)
    #define GET_PROC(lib, name) GetProcAddress((HMODULE)lib, name)
    #define FREE_LIBRARY(lib) FreeLibrary((HMODULE)lib)
    #define LIB_EXTENSION ".dll"
#else
    #include <dlfcn.h>
    #define LOAD_LIBRARY(path) dlopen(path, RTLD_NOW | RTLD_LOCAL)
    #define GET_PROC(lib, name) dlsym(lib, name)
    #define FREE_LIBRARY(lib) dlclose(lib)
    #if LL_DARWIN
        #define LIB_EXTENSION ".dylib"
    #else
        #define LIB_EXTENSION ".so"
    #endif
#endif

// For WebRTC TTS interface
#include <llwebrtc.h>

// Audio constants
static const int WEBRTC_SAMPLE_RATE = 48000;

// Static callback for eSpeak audio synthesis
static std::vector<int16_t>* s_outputBuffer = nullptr;
static int espeakSynthCallback(short* wav, int numsamples, void* events)
{
    if (wav && numsamples > 0 && s_outputBuffer)
    {
        s_outputBuffer->insert(s_outputBuffer->end(), wav, wav + numsamples);
    }
    return 0;  // Continue synthesis
}

FSTTS::FSTTS()
{
    LL_INFOS("TTS") << "FSTTS constructor" << LL_ENDL;
}

FSTTS::~FSTTS()
{
    shutdown();
}

std::vector<std::string> FSTTS::getDefaultLibraryPaths()
{
    std::vector<std::string> paths;
    
#if LL_WINDOWS
    // Windows typical locations
    paths.push_back("espeak-ng.dll");
    paths.push_back("C:\\Program Files\\eSpeak NG\\libespeak-ng.dll");
    paths.push_back("C:\\Program Files (x86)\\eSpeak NG\\libespeak-ng.dll");
#elif LL_DARWIN
    // macOS typical locations
    paths.push_back("libespeak-ng.dylib");
    paths.push_back("/usr/local/lib/libespeak-ng.dylib");
    paths.push_back("/opt/homebrew/lib/libespeak-ng.dylib");
    paths.push_back("/usr/lib/libespeak-ng.dylib");
#else
    // Linux typical locations
    paths.push_back("libespeak-ng.so.1");
    paths.push_back("libespeak-ng.so");
    paths.push_back("/usr/lib/libespeak-ng.so.1");
    paths.push_back("/usr/lib/x86_64-linux-gnu/libespeak-ng.so.1");
    paths.push_back("/usr/lib64/libespeak-ng.so.1");
    paths.push_back("/usr/local/lib/libespeak-ng.so.1");
#endif
    
    return paths;
}

bool FSTTS::loadLibrary()
{
    if (mLibraryHandle)
    {
        return true; // Already loaded
    }

    std::vector<std::string> pathsToTry;
    
    // If user specified a path, try that first
    if (!mLibraryPath.empty())
    {
        pathsToTry.push_back(mLibraryPath);
    }
    
    // Add default paths
    std::vector<std::string> defaultPaths = getDefaultLibraryPaths();
    pathsToTry.insert(pathsToTry.end(), defaultPaths.begin(), defaultPaths.end());

    for (const auto& path : pathsToTry)
    {
        LL_DEBUGS("TTS") << "Trying to load eSpeak from: " << path << LL_ENDL;
        
        mLibraryHandle = LOAD_LIBRARY(path.c_str());
        if (mLibraryHandle)
        {
            LL_INFOS("TTS") << "Successfully loaded eSpeak NG from: " << path << LL_ENDL;
            mLibraryPath = path;
            return true;
        }
    }

#if LL_WINDOWS
    DWORD error = GetLastError();
    mStatusMessage = "Could not find eSpeak NG library. Please install eSpeak NG from https://github.com/espeak-ng/espeak-ng/releases";
    LL_WARNS("TTS") << "Failed to load eSpeak NG. Windows error: " << error << LL_ENDL;
#else
    const char* error = dlerror();
    mStatusMessage = std::string("Could not find eSpeak NG library: ") + (error ? error : "unknown error");
    LL_WARNS("TTS") << "Failed to load eSpeak NG: " << (error ? error : "unknown") << LL_ENDL;
#endif

    return false;
}

void FSTTS::unloadLibrary()
{
    if (mLibraryHandle)
    {
        FREE_LIBRARY(mLibraryHandle);
        mLibraryHandle = nullptr;
    }
    
    // Clear function pointers
    p_espeak_Initialize = nullptr;
    p_espeak_Terminate = nullptr;
    p_espeak_Synth = nullptr;
    p_espeak_Synchronize = nullptr;
    p_espeak_Cancel = nullptr;
    p_espeak_SetSynthCallback = nullptr;
    p_espeak_SetParameter = nullptr;
    p_espeak_SetVoiceByName = nullptr;
    p_espeak_ListVoices = nullptr;
    
    mLibraryLoaded = false;
}

bool FSTTS::loadSymbols()
{
    if (!mLibraryHandle)
    {
        return false;
    }

    // Load all required symbols
    p_espeak_Initialize = (espeak_Initialize_t)GET_PROC(mLibraryHandle, "espeak_Initialize");
    p_espeak_Terminate = (espeak_Terminate_t)GET_PROC(mLibraryHandle, "espeak_Terminate");
    p_espeak_Synth = (espeak_Synth_t)GET_PROC(mLibraryHandle, "espeak_Synth");
    p_espeak_Synchronize = (espeak_Synchronize_t)GET_PROC(mLibraryHandle, "espeak_Synchronize");
    p_espeak_Cancel = (espeak_Cancel_t)GET_PROC(mLibraryHandle, "espeak_Cancel");
    p_espeak_SetSynthCallback = (espeak_SetSynthCallback_t)GET_PROC(mLibraryHandle, "espeak_SetSynthCallback");
    p_espeak_SetParameter = (espeak_SetParameter_t)GET_PROC(mLibraryHandle, "espeak_SetParameter");
    p_espeak_SetVoiceByName = (espeak_SetVoiceByName_t)GET_PROC(mLibraryHandle, "espeak_SetVoiceByName");
    p_espeak_ListVoices = (espeak_ListVoices_t)GET_PROC(mLibraryHandle, "espeak_ListVoices");

    // Check required symbols
    if (!p_espeak_Initialize || !p_espeak_Terminate || !p_espeak_Synth ||
        !p_espeak_Synchronize || !p_espeak_SetSynthCallback || !p_espeak_SetParameter ||
        !p_espeak_SetVoiceByName)
    {
        LL_WARNS("TTS") << "Failed to load required eSpeak symbols" << LL_ENDL;
        mStatusMessage = "eSpeak NG library found but missing required functions. Please update to a newer version.";
        return false;
    }

    return true;
}

bool FSTTS::init()
{
    if (mInitialized)
    {
        return mLibraryLoaded;
    }

    LL_INFOS("TTS") << "Initializing TTS engine (dynamic loading)..." << LL_ENDL;

    // Try to load the library
    if (!loadLibrary())
    {
        LL_WARNS("TTS") << "eSpeak NG not installed on this system. TTS will be unavailable." << LL_ENDL;
        LL_WARNS("TTS") << "To enable TTS, install eSpeak NG from: https://github.com/espeak-ng/espeak-ng" << LL_ENDL;
        mInitialized = true;  // Mark as initialized but not loaded
        return false;
    }

    // Load function symbols
    if (!loadSymbols())
    {
        unloadLibrary();
        mInitialized = true;
        return false;
    }

    // Initialize eSpeak
    mSampleRate = p_espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, nullptr, 0);
    
    if (mSampleRate == -1)
    {
        LL_WARNS("TTS") << "Failed to initialize eSpeak engine" << LL_ENDL;
        mStatusMessage = "eSpeak NG library loaded but initialization failed. Check if espeak-ng-data is installed.";
        unloadLibrary();
        mInitialized = true;
        return false;
    }

    LL_INFOS("TTS") << "eSpeak initialized with sample rate: " << mSampleRate << " Hz" << LL_ENDL;

    // Set default voice
    if (p_espeak_SetVoiceByName)
    {
        p_espeak_SetVoiceByName("en");
    }

    // Set synthesis callback
    if (p_espeak_SetSynthCallback)
    {
        p_espeak_SetSynthCallback(espeakSynthCallback);
    }

    // Try to get the WebRTC TTS interface
    mTTSInterface = llwebrtc::getTTSInterface();
    if (mTTSInterface)
    {
        LL_INFOS("TTS") << "WebRTC TTS interface available for voice injection" << LL_ENDL;
    }
    else
    {
        LL_WARNS("TTS") << "WebRTC TTS interface not available - voice injection disabled" << LL_ENDL;
    }

    mLibraryLoaded = true;
    mInitialized = true;
    mStatusMessage = "eSpeak NG loaded successfully";

    // Start worker thread
    mShuttingDown = false;
    mWorkerThread = std::thread(&FSTTS::workerThread, this);

    LL_INFOS("TTS") << "TTS engine initialized successfully" << LL_ENDL;
    return true;
}

void FSTTS::shutdown()
{
    if (!mInitialized)
    {
        return;
    }

    LL_INFOS("TTS") << "Shutting down TTS engine..." << LL_ENDL;

    // Signal shutdown and wake worker thread
    {
        std::lock_guard<std::mutex> lock(mQueueMutex);
        mShuttingDown = true;
    }
    mQueueCondition.notify_all();

    // Wait for worker thread to finish
    if (mWorkerThread.joinable())
    {
        mWorkerThread.join();
    }

    // Terminate eSpeak if loaded
    if (mLibraryLoaded && p_espeak_Terminate)
    {
        p_espeak_Terminate();
    }

    // Unload library
    unloadLibrary();

    mInitialized = false;
    mTTSInterface = nullptr;

    LL_INFOS("TTS") << "TTS engine shutdown complete" << LL_ENDL;
}

std::string FSTTS::getStatusMessage() const
{
    if (!mInitialized)
    {
        return "TTS not initialized";
    }
    return mStatusMessage;
}

void FSTTS::setLibraryPath(const std::string& path)
{
    if (!mInitialized)
    {
        mLibraryPath = path;
    }
    else
    {
        LL_WARNS("TTS") << "Cannot change library path after initialization" << LL_ENDL;
    }
}

void FSTTS::speakLocal(const std::string& text, bool interrupt)
{
    speak(text, OutputMode::LOCAL_ONLY, interrupt);
}

void FSTTS::speakToVoice(const std::string& text, bool interrupt)
{
    speak(text, OutputMode::VOICE_ONLY, interrupt);
}

void FSTTS::speak(const std::string& text, OutputMode mode, bool interrupt)
{
    if (!isAvailable())
    {
        LL_WARNS("TTS") << "TTS not available, cannot speak" << LL_ENDL;
        return;
    }

    if (text.empty())
    {
        return;
    }

    // Check if voice mode is requested but not available
    if ((mode == OutputMode::VOICE_ONLY || mode == OutputMode::BOTH) && !mTTSInterface)
    {
        LL_WARNS("TTS") << "Voice TTS requested but WebRTC interface not available" << LL_ENDL;
        if (mode == OutputMode::VOICE_ONLY)
        {
            return;
        }
        // Fall back to local only for BOTH mode
        mode = OutputMode::LOCAL_ONLY;
    }

    SpeechRequest request;
    request.text = text;
    request.mode = mode;
    request.interrupt = interrupt;

    {
        std::lock_guard<std::mutex> lock(mQueueMutex);
        
        if (interrupt)
        {
            // Clear the queue for immediate speech
            std::queue<SpeechRequest> empty;
            std::swap(mSpeechQueue, empty);
        }
        
        mSpeechQueue.push(request);
    }
    
    mQueueCondition.notify_one();
}

void FSTTS::stop()
{
    if (mLibraryLoaded && p_espeak_Cancel)
    {
        p_espeak_Cancel();
    }
    
    // Clear pending requests
    {
        std::lock_guard<std::mutex> lock(mQueueMutex);
        std::queue<SpeechRequest> empty;
        std::swap(mSpeechQueue, empty);
    }

    // Clear any pending TTS audio in WebRTC
    if (mTTSInterface)
    {
        mTTSInterface->clearTTSQueue();
    }

    mSpeaking = false;
}

bool FSTTS::isSpeaking() const
{
    if (mSpeaking)
    {
        return true;
    }
    
    // Also check if there's audio still playing through WebRTC
    if (mTTSInterface && mTTSInterface->isTTSPlaying())
    {
        return true;
    }
    
    return false;
}

void FSTTS::setVoice(Voice voice)
{
    mCurrentVoice = voice;
    
    if (mLibraryLoaded && p_espeak_SetVoiceByName)
    {
        std::string voiceName = voiceToEspeakName(voice);
        p_espeak_SetVoiceByName(voiceName.c_str());
    }
}

void FSTTS::setRate(int rate)
{
    mRate = std::max(80, std::min(450, rate));
    
    if (mLibraryLoaded && p_espeak_SetParameter)
    {
        p_espeak_SetParameter(espeakRATE, mRate, 0);
    }
}

void FSTTS::setPitch(int pitch)
{
    mPitch = std::max(0, std::min(99, pitch));
    
    if (mLibraryLoaded && p_espeak_SetParameter)
    {
        p_espeak_SetParameter(espeakPITCH, mPitch, 0);
    }
}

void FSTTS::setVolume(float volume)
{
    mVolume = std::max(0.0f, std::min(1.0f, volume));
    
    if (mLibraryLoaded && p_espeak_SetParameter)
    {
        int espeakVol = static_cast<int>(mVolume * 100.0f);
        p_espeak_SetParameter(espeakVOLUME, espeakVol, 0);
    }

    if (mTTSInterface)
    {
        mTTSInterface->setTTSVolume(mVolume);
    }
}

void FSTTS::setLanguage(const std::string& language)
{
    mLanguage = language;
    
    if (mLibraryLoaded && p_espeak_SetVoiceByName)
    {
        std::string voiceName = language;
        if (mCurrentVoice != Voice::DEFAULT)
        {
            voiceName = voiceToEspeakName(mCurrentVoice);
        }
        p_espeak_SetVoiceByName(voiceName.c_str());
    }
}

LLSD FSTTS::getAvailableVoices() const
{
    LLSD voices = LLSD::emptyArray();
    
    if (!mLibraryLoaded || !p_espeak_ListVoices)
    {
        return voices;
    }

    const espeak_VOICE** voiceList = p_espeak_ListVoices(nullptr);
    if (voiceList)
    {
        for (int i = 0; voiceList[i] != nullptr; ++i)
        {
            LLSD voice;
            voice["name"] = voiceList[i]->name ? voiceList[i]->name : "";
            voice["identifier"] = voiceList[i]->identifier ? voiceList[i]->identifier : "";
            if (voiceList[i]->languages)
            {
                voice["languages"] = voiceList[i]->languages;
            }
            voice["gender"] = static_cast<int>(voiceList[i]->gender);
            voices.append(voice);
        }
    }
    
    return voices;
}

LLSD FSTTS::getAvailableLanguages() const
{
    LLSD languages = LLSD::emptyArray();
    
    if (!mLibraryLoaded || !p_espeak_ListVoices)
    {
        return languages;
    }

    std::set<std::string> langSet;
    const espeak_VOICE** voiceList = p_espeak_ListVoices(nullptr);
    if (voiceList)
    {
        for (int i = 0; voiceList[i] != nullptr; ++i)
        {
            if (voiceList[i]->languages)
            {
                const char* langs = voiceList[i]->languages;
                while (*langs)
                {
                    langs++; // Skip priority
                    if (*langs)
                    {
                        langSet.insert(langs);
                        langs += strlen(langs) + 1;
                    }
                }
            }
        }
    }
    
    for (const auto& lang : langSet)
    {
        languages.append(lang);
    }
    
    return languages;
}

void FSTTS::workerThread()
{
    LL_INFOS("TTS") << "TTS worker thread started" << LL_ENDL;

    while (true)
    {
        SpeechRequest request;
        
        {
            std::unique_lock<std::mutex> lock(mQueueMutex);
            
            mQueueCondition.wait(lock, [this] {
                return mShuttingDown || !mSpeechQueue.empty();
            });
            
            if (mShuttingDown && mSpeechQueue.empty())
            {
                break;
            }
            
            if (!mSpeechQueue.empty())
            {
                request = mSpeechQueue.front();
                mSpeechQueue.pop();
            }
            else
            {
                continue;
            }
        }
        
        processSpeechRequest(request);
    }

    LL_INFOS("TTS") << "TTS worker thread exiting" << LL_ENDL;
}

void FSTTS::processSpeechRequest(const SpeechRequest& request)
{
    mSpeaking = true;

    LL_DEBUGS("TTS") << "Processing TTS request: " << request.text.substr(0, 50) 
                     << (request.text.length() > 50 ? "..." : "") << LL_ENDL;

    std::vector<int16_t> samples;
    int sampleRate = 0;
    
    if (!generateAudio(request.text, samples, sampleRate))
    {
        LL_WARNS("TTS") << "Failed to generate audio for text" << LL_ENDL;
        mSpeaking = false;
        return;
    }

    LL_DEBUGS("TTS") << "Generated " << samples.size() << " samples at " << sampleRate << " Hz" << LL_ENDL;

    switch (request.mode)
    {
        case OutputMode::LOCAL_ONLY:
            playLocal(samples, sampleRate);
            break;

        case OutputMode::VOICE_ONLY:
            if (mTTSInterface)
            {
                std::vector<int16_t> resampled;
                if (sampleRate != WEBRTC_SAMPLE_RATE)
                {
                    resampleTo48kHz(samples, sampleRate, resampled);
                    sendToVoice(resampled);
                }
                else
                {
                    sendToVoice(samples);
                }
            }
            break;

        case OutputMode::BOTH:
            playLocal(samples, sampleRate);
            
            if (mTTSInterface)
            {
                std::vector<int16_t> resampled;
                if (sampleRate != WEBRTC_SAMPLE_RATE)
                {
                    resampleTo48kHz(samples, sampleRate, resampled);
                    sendToVoice(resampled);
                }
                else
                {
                    sendToVoice(samples);
                }
            }
            break;
    }

    mSpeaking = false;
}

bool FSTTS::generateAudio(const std::string& text, std::vector<int16_t>& outSamples, int& outSampleRate)
{
    if (!mLibraryLoaded || !p_espeak_Synth || !p_espeak_Synchronize)
    {
        return false;
    }

    if (text.empty())
    {
        return false;
    }

    outSampleRate = mSampleRate;
    outSamples.clear();
    outSamples.reserve(outSampleRate * 10);  // Reserve ~10 seconds

    // Set up output buffer for callback
    s_outputBuffer = &outSamples;

    // Synthesize
    unsigned int flags = espeakCHARS_UTF8 | espeakENDPAUSE;
    
    p_espeak_Synth(
        text.c_str(),
        text.length() + 1,
        0,              // Start position
        POS_CHARACTER,
        0,              // End position (0 = no end)
        flags,
        nullptr,        // Unique identifier
        nullptr         // User data
    );

    p_espeak_Synchronize();

    s_outputBuffer = nullptr;

    if (outSamples.empty())
    {
        LL_WARNS("TTS") << "No audio generated" << LL_ENDL;
        return false;
    }

    LL_DEBUGS("TTS") << "Generated " << outSamples.size() << " samples" << LL_ENDL;
    return true;
}

void FSTTS::resampleTo48kHz(const std::vector<int16_t>& input, int inputRate, 
                             std::vector<int16_t>& output)
{
    if (inputRate == WEBRTC_SAMPLE_RATE)
    {
        output = input;
        return;
    }

    double ratio = static_cast<double>(WEBRTC_SAMPLE_RATE) / static_cast<double>(inputRate);
    size_t outputSize = static_cast<size_t>(input.size() * ratio) + 1;
    output.resize(outputSize);

    for (size_t i = 0; i < outputSize; ++i)
    {
        double srcPos = static_cast<double>(i) / ratio;
        size_t srcIndex = static_cast<size_t>(srcPos);
        double frac = srcPos - srcIndex;

        if (srcIndex >= input.size() - 1)
        {
            output[i] = input.back();
        }
        else
        {
            double sample = input[srcIndex] * (1.0 - frac) + input[srcIndex + 1] * frac;
            output[i] = static_cast<int16_t>(sample);
        }
    }

    LL_DEBUGS("TTS") << "Resampled from " << inputRate << "Hz to " << WEBRTC_SAMPLE_RATE 
                     << "Hz: " << input.size() << " -> " << output.size() << " samples" << LL_ENDL;
}

void FSTTS::sendToVoice(const std::vector<int16_t>& samples)
{
    if (!mTTSInterface || samples.empty())
    {
        return;
    }

    LL_DEBUGS("TTS") << "Sending " << samples.size() << " samples to WebRTC voice" << LL_ENDL;

    mTTSInterface->queueTTSAudio(
        samples.data(),
        samples.size(),
        WEBRTC_SAMPLE_RATE,
        1,     // Mono
        true   // Replace mic audio
    );
}

void FSTTS::playLocal(const std::vector<int16_t>& samples, int sampleRate)
{
    // TODO: Implement local playback through LLAudioEngine
    LL_DEBUGS("TTS") << "Local playback not yet implemented (" << samples.size() 
                     << " samples at " << sampleRate << " Hz)" << LL_ENDL;
}

std::string FSTTS::voiceToEspeakName(Voice voice) const
{
    switch (voice)
    {
        case Voice::DEFAULT:
            return mLanguage;
        case Voice::MALE1:
            return mLanguage + "+m1";
        case Voice::MALE2:
            return mLanguage + "+m2";
        case Voice::MALE3:
            return mLanguage + "+m3";
        case Voice::FEMALE1:
            return mLanguage + "+f1";
        case Voice::FEMALE2:
            return mLanguage + "+f2";
        case Voice::FEMALE3:
            return mLanguage + "+f3";
        default:
            return mLanguage;
    }
}
