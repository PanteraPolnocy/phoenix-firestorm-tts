/**
 * @file fsfloatertts.h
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

#ifndef FS_FLOATERTTS_H
#define FS_FLOATERTTS_H

#include "llfloater.h"

class LLButton;
class LLTextEditor;
class LLSliderCtrl;
class LLComboBox;

/**
 * @class FSFloaterTTS
 * @brief Floater providing TTS controls for speaking text through voice chat
 *
 * This floater allows users to:
 * - Type text to be spoken
 * - Choose output mode (local, voice, or both)
 * - Adjust voice settings (rate, pitch, volume)
 * - Select voice/language
 */
class FSFloaterTTS : public LLFloater
{
public:
    FSFloaterTTS(const LLSD& key);
    ~FSFloaterTTS() override;

    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;

private:
    // UI callbacks
    void onSpeakClicked();
    void onStopClicked();
    void onClearClicked();
    void onRateChanged();
    void onPitchChanged();
    void onVolumeChanged();
    void onVoiceChanged();
    void onModeChanged();

    // Update UI state
    void updateControls();

    // UI elements
    LLTextEditor* mTextEditor{nullptr};
    LLButton* mSpeakButton{nullptr};
    LLButton* mStopButton{nullptr};
    LLButton* mClearButton{nullptr};
    LLSliderCtrl* mRateSlider{nullptr};
    LLSliderCtrl* mPitchSlider{nullptr};
    LLSliderCtrl* mVolumeSlider{nullptr};
    LLComboBox* mVoiceCombo{nullptr};
    LLComboBox* mModeCombo{nullptr};
};

#endif // FS_FLOATERTTS_H

