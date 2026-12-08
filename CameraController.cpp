#define NOMINMAX
#include "CameraController.h"
#include "Player.h"
#include <algorithm>
#include <cmath>


void CameraController::Initialize(KamataEngine::Camera* camera) {
	camera_ = camera;
	if (camera_) {
		camera_->farZ = 1000.0f;
		camera_->rotation_ = {std::atan2(targetOffset_.y, -targetOffset_.z), 0.0f, 0.0f};
	}
}

void CameraController::PauseScroll() {
	isScrollPaused_ = true;
	scrollPauseTimer_ = 0.0f;
	if (target_) {
		// 停止中にプレイヤーがスクロール速度で押し戻されないようにする。
		target_->SetAutoRunSpeed(0.0f);
	}
}

void CameraController::SetTransitionScrollLock(bool locked) {
	isTransitionScrollLocked_ = locked;
	if (target_) {
		// このシーンでは強制スクロールを行わない。
		target_->SetAutoRunSpeed(0.0f);
	}
}

void CameraController::StartShake(int frames, float strength) {
	shakeFrames_ = frames;
	shakeStrength_ = strength;
}

void CameraController::UpdateShake() {
	if (!camera_) {
		return;
	}

	// 前フレームの揺れを先に戻し、カメラ位置がずれ続けないようにする。
	camera_->translation_.x -= shakeOffset_.x;
	camera_->translation_.y -= shakeOffset_.y;
	shakeOffset_ = {};

	if (shakeFrames_ > 0) {
		std::uniform_real_distribution<float> offsetDistribution(-shakeStrength_, shakeStrength_);
		shakeOffset_.x = offsetDistribution(randomEngine_);
		shakeOffset_.y = offsetDistribution(randomEngine_);
		camera_->translation_.x += shakeOffset_.x;
		camera_->translation_.y += shakeOffset_.y;
		--shakeFrames_;
	}

	camera_->UpdateMatrix();
}

void CameraController::Reset() {
	if (!camera_ || !target_) {
		return;
	}
	shakeFrames_ = 0;
	shakeStrength_ = 0.0f;
	shakeOffset_ = {};
	// 追従対象のワールドトランスフォームを参照
	const KamataEngine::WorldTransform& targetWorldTransform = target_->GetWorldTransform();
	KamataEngine::Vector3 followPosition = targetWorldTransform.translation_;
	if (hasFollowBounds_) {
		followPosition.x = std::clamp(followPosition.x, followBounds_.left, followBounds_.right);
		followPosition.z = std::clamp(followPosition.z, followBounds_.bottom, followBounds_.top);
	}

	// プレイヤーが画面中央に来るよう、スライドの追従式で位置を合わせる。
	fixedCameraX_ = followPosition.x;
	camera_->translation_ = followPosition + targetOffset_;
	if (!followHorizontal_) {
		camera_->translation_.x = fixedCameraX_;
	}
	camera_->rotation_ = {std::atan2(targetOffset_.y, -targetOffset_.z), 0.0f, 0.0f};

	camera_->UpdateMatrix();
}

void CameraController::Update() {
	// 追従対象がいなければ何もしない
	if (!camera_ || !target_) {
		return;
	}

	// 前回の画面揺れを取り除いてから、通常のカメラ位置を計算する。
	camera_->translation_.x -= shakeOffset_.x;
	camera_->translation_.y -= shakeOffset_.y;
	shakeOffset_ = {};

	// --- 追従対象のワールドトランスフォームを参照 ---
	const KamataEngine::WorldTransform& targetWorldTransform = target_->GetWorldTransform();
	KamataEngine::Vector3 followPosition = targetWorldTransform.translation_;
	if (hasFollowBounds_) {
		followPosition.x = std::clamp(followPosition.x, followBounds_.left, followBounds_.right);
		followPosition.z = std::clamp(followPosition.z, followBounds_.bottom, followBounds_.top);
	}

	// ノックバックから1秒以上経ち、プレイヤーが着地したらノックバック状態を解除する。
	if (isScrollPaused_) {
		scrollPauseTimer_ += 1.0f / 60.0f;
		if (scrollPauseTimer_ >= 1.0f && target_->IsOnGround()) {
			isScrollPaused_ = false;
			target_->SetAutoRunSpeed(0.0f);
			target_->CompleteBossHitKnockback();
		}
	}

	// 強制スクロールをせず、プレイヤーの位置を中心にカメラを追従させる。
	camera_->translation_ = followPosition + targetOffset_;
	if (!followHorizontal_) {
		camera_->translation_.x = fixedCameraX_;
	}

	// 通常のカメラ移動のあとに揺れを重ねる。
	UpdateShake();
}
