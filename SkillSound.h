#pragma once

#include "KamataEngine.h"

// スキル・ゲームオーバーのSEは一度だけ読み込み、既存のWAV再生経路で鳴らす。
inline void PlayESkillSound() {
	static const uint32_t soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/e_skill.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}

inline void PlayRSkillSound() {
	static const uint32_t soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/r_skill.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}

inline void PlayGameOverSound() {
	static const uint32_t soundHandle = KamataEngine::Audio::GetInstance()->LoadWave("ui_sounds/gameover.wav");
	KamataEngine::Audio::GetInstance()->PlayWave(soundHandle, false, 0.5f);
}