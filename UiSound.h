#pragma once

#include "KamataEngine.h"

// UI用サウンドは一度だけ読み込み、タイトル・ポーズ・クリア画面で共有する。
inline void PlayUiCursorMoveSound() {
	static const auto soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/cursor_move.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}

inline void PlayUiConfirmSound() {
	static const auto soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/confirm.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}
inline void PlayCoinPickupSound() {
	static const auto soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/coin_pickup.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.2f);
}

inline void PlayItemPurchaseSound() {
	static const auto soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/item_purchase.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}

struct GateOpenSoundPlayback {
	uint32_t voiceHandle = 0;
	bool active = false;
};

inline GateOpenSoundPlayback& GetGateOpenSoundPlayback() {
	static GateOpenSoundPlayback playback;
	return playback;
}

inline void PlayGateOpenSound() {
	KamataEngine::Audio* audio = KamataEngine::Audio::GetInstance();
	static const auto soundHandle = audio->LoadWave("ui_sounds/gate_open.wav");
	GateOpenSoundPlayback& playback = GetGateOpenSoundPlayback();
	if (playback.active && audio->IsPlaying(playback.voiceHandle)) {
		audio->StopWave(playback.voiceHandle);
	}
	playback.voiceHandle = audio->PlayWave(soundHandle, false, 0.5f);
	playback.active = true;
}

inline void StopGateOpenSound() {
	GateOpenSoundPlayback& playback = GetGateOpenSoundPlayback();
	if (!playback.active) {
		return;
	}
	KamataEngine::Audio* audio = KamataEngine::Audio::GetInstance();
	if (audio->IsPlaying(playback.voiceHandle)) {
		audio->StopWave(playback.voiceHandle);
	}
	playback.active = false;
}

inline void PlayDodgeSound() {
	static const auto soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/kaihi.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}
inline void PlayPlayerDamageSound() {
	static const auto soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/player_damage.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}

inline void PlayBossRoarSound() {
	static const auto soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/boss_roar.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}

inline void PlayResultSound() {
	KamataEngine::Audio* audio = KamataEngine::Audio::GetInstance();
	static const auto soundHandle = audio->LoadWave("ui_sounds/result_se.wav");
	audio->PlayWave(soundHandle, false, 0.5f);
}

inline void PlayBossSummonSound() {
	static const auto soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/boss_summon.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.2f);
}

inline void PlayBossWarningSound() {
	static const auto soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/boss_warning.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}
