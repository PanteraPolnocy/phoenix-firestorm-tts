/**
 * @file fsfloatertts.cpp
 * @brief Floater for Text-to-Speech controls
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
#include "fsfloatertts.h"
#include "fstts.h"

#include "llbutton.h"
#include "lltexteditor.h"
#include "lltextbox.h"
#include "llsliderctrl.h"
#include "llcombobox.h"
#include "llstring.h"

FSFloaterTTS::FSFloaterTTS(const LLSD& key)
    : LLFloater(key)
{
}

FSFloaterTTS::~FSFloaterTTS()
{
}

bool FSFloaterTTS::postBuild()
{
    // Get UI elements
    mTextEditor = getChild<LLTextEditor>("tts_text");
    mSpeakButton = getChild<LLButton>("speak_btn");
    mStopButton = getChild<LLButton>("stop_btn");
    mClearButton = getChild<LLButton>("clear_btn");
    mRateSlider = getChild<LLSliderCtrl>("rate_slider");
    mPitchSlider = getChild<LLSliderCtrl>("pitch_slider");
    mVolumeSlider = getChild<LLSliderCtrl>("volume_slider");
    mVoiceCombo = getChild<LLComboBox>("voice_combo");
    mModeCombo = getChild<LLComboBox>("mode_combo");

    // Set up callbacks
    mSpeakButton->setCommitCallback([this](LLUICtrl*, const LLSD&) { onSpeakClicked(); });
    mStopButton->setCommitCallback([this](LLUICtrl*, const LLSD&) { onStopClicked(); });
    mClearButton->setCommitCallback([this](LLUICtrl*, const LLSD&) { onClearClicked(); });
    mRateSlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onRateChanged(); });
    mPitchSlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onPitchChanged(); });
    mVolumeSlider->setCommitCallback([this](LLUICtrl*, const LLSD&) { onVolumeChanged(); });
    mVoiceCombo->setCommitCallback([this](LLUICtrl*, const LLSD&) { onVoiceChanged(); });
    mModeCombo->setCommitCallback([this](LLUICtrl*, const LLSD&) { onModeChanged(); });

    // Populate voice combo (using translatable strings)
    mVoiceCombo->add(getString("voice_default"), static_cast<int>(FSTTS::Voice::DEFAULT));
    mVoiceCombo->add(getString("voice_male1"), static_cast<int>(FSTTS::Voice::MALE1));
    mVoiceCombo->add(getString("voice_male2"), static_cast<int>(FSTTS::Voice::MALE2));
    mVoiceCombo->add(getString("voice_male3"), static_cast<int>(FSTTS::Voice::MALE3));
    mVoiceCombo->add(getString("voice_female1"), static_cast<int>(FSTTS::Voice::FEMALE1));
    mVoiceCombo->add(getString("voice_female2"), static_cast<int>(FSTTS::Voice::FEMALE2));
    mVoiceCombo->add(getString("voice_female3"), static_cast<int>(FSTTS::Voice::FEMALE3));
    mVoiceCombo->selectFirstItem();

    // Populate mode combo (using translatable strings)
    mModeCombo->add(getString("mode_local"), static_cast<int>(FSTTS::OutputMode::LOCAL_ONLY));
    mModeCombo->add(getString("mode_voice"), static_cast<int>(FSTTS::OutputMode::VOICE_ONLY));
    mModeCombo->add(getString("mode_both"), static_cast<int>(FSTTS::OutputMode::BOTH));
    mModeCombo->selectByValue(static_cast<int>(FSTTS::OutputMode::VOICE_ONLY));

    // Set default slider values
    mRateSlider->setValue(175);  // Default rate
    mPitchSlider->setValue(50);  // Default pitch
    mVolumeSlider->setValue(1.0);  // Full volume

    // Set initial status text
    LLTextBox* statusText = getChild<LLTextBox>("status_text");
    if (statusText)
    {
        statusText->setText(getString("status_default"));
    }

    updateControls();

    return true;
}

void FSFloaterTTS::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);

    // Initialize TTS if needed
    if (!FSTTS::instanceExists() || !FSTTS::instance().isAvailable())
    {
        bool success = FSTTS::instance().init();
        
        // Update status text with result
        LLTextBox* statusText = getChild<LLTextBox>("status_text");
        if (statusText)
        {
            if (success)
            {
                statusText->setText(getString("status_success"));
            }
            else
            {
                std::string reason = FSTTS::instance().getStatusMessage();
                LLStringUtil::format_map_t args;
                args["[REASON]"] = reason;
                statusText->setText(getString("status_unavailable", args));
            }
        }
    }

    updateControls();
}

void FSFloaterTTS::onClose(bool app_quitting)
{
    // Stop any ongoing speech
    if (FSTTS::instanceExists() && FSTTS::instance().isAvailable())
    {
        FSTTS::instance().stop();
    }

    LLFloater::onClose(app_quitting);
}

void FSFloaterTTS::onSpeakClicked()
{
    if (!FSTTS::instanceExists() || !FSTTS::instance().isAvailable())
    {
        // TTS not available - the status text already shows why
        return;
    }

    std::string text = mTextEditor->getText();
    if (text.empty())
    {
        return;
    }

    // Get selected mode
    FSTTS::OutputMode mode = static_cast<FSTTS::OutputMode>(mModeCombo->getValue().asInteger());

    // Speak the text
    FSTTS::instance().speak(text, mode, true);

    updateControls();
}

void FSFloaterTTS::onStopClicked()
{
    if (FSTTS::instanceExists() && FSTTS::instance().isAvailable())
    {
        FSTTS::instance().stop();
    }

    updateControls();
}

void FSFloaterTTS::onClearClicked()
{
    mTextEditor->setText(LLStringUtil::null);
}

void FSFloaterTTS::onRateChanged()
{
    if (FSTTS::instanceExists() && FSTTS::instance().isAvailable())
    {
        int rate = static_cast<int>(mRateSlider->getValue().asReal());
        FSTTS::instance().setRate(rate);
    }
}

void FSFloaterTTS::onPitchChanged()
{
    if (FSTTS::instanceExists() && FSTTS::instance().isAvailable())
    {
        int pitch = static_cast<int>(mPitchSlider->getValue().asReal());
        FSTTS::instance().setPitch(pitch);
    }
}

void FSFloaterTTS::onVolumeChanged()
{
    if (FSTTS::instanceExists() && FSTTS::instance().isAvailable())
    {
        float volume = static_cast<float>(mVolumeSlider->getValue().asReal());
        FSTTS::instance().setVolume(volume);
    }
}

void FSFloaterTTS::onVoiceChanged()
{
    if (FSTTS::instanceExists() && FSTTS::instance().isAvailable())
    {
        FSTTS::Voice voice = static_cast<FSTTS::Voice>(mVoiceCombo->getValue().asInteger());
        FSTTS::instance().setVoice(voice);
    }
}

void FSFloaterTTS::onModeChanged()
{
    // Mode is read when speak is clicked, nothing to do here
}

void FSFloaterTTS::updateControls()
{
    bool available = FSTTS::instanceExists() && FSTTS::instance().isAvailable();
    bool speaking = available && FSTTS::instance().isSpeaking();

    mSpeakButton->setEnabled(available && !speaking);
    mStopButton->setEnabled(speaking);
    mRateSlider->setEnabled(available);
    mPitchSlider->setEnabled(available);
    mVolumeSlider->setEnabled(available);
    mVoiceCombo->setEnabled(available);
    mModeCombo->setEnabled(available);
}

