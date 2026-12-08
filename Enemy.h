#pragma once
#include "KamataEngine.h"
#include <vector>

class MapChipField;
#include "Collision.h"

// KamataEngine:: を省略できるようにする
using namespace KamataEngine;

class Player;
class GameScene;

struct TopDownFlowField {
	int width = 0;
	int height = 0;
	float originX = 0.0f;
	float originZ = 0.0f;
	float cellSize = 1.0f;
	std::vector<Vector2> directions;
};

class Enemy {
public:

	enum class Behavior {
		kRoot,  // 歩行（通常状態）
		kDeath, // デス演出
		kUnknown, // 👑【追加】遷移リクエストがない状態を表す
	};

	/// <summary>
	/// 初期化
	/// </summary>
	void Initialize(Model* model, Camera* camera, const Vector3& position);

	/// <summary>
	/// 更新
	/// </summary>
	void Update();

	/// <summary>
	/// 描画
	/// </summary>
	/// <param name="camera">カメラ</param>
	void Draw(Camera* camera);

	// ワールド変換を取得するゲッター（後でプレイヤーとの当たり判定で使います）
	const WorldTransform& GetWorldTransform() const { return worldTransform_; }

	Vector3 GetWorldPosition();

		// AABBを取得するゲッター関数
	AABB GetAABB();

	void OnCollision(const Player* player);
	bool OnProjectileHit(int damage = 1);

	bool IsDead() const { return isDead_; }
	bool IsDying() const { return behavior_ == Behavior::kDeath || behaviorRequest_ == Behavior::kDeath; }
	bool IsTopDownAttackTelegraph() const { return topDownAttackTelegraph_; }
	bool IsTopDownAttackDashing() const { return topDownAttackDashing_; }
	Vector2 GetTopDownAttackDirection() const { return topDownAttackDirection_; }
	float GetTopDownAttackRange() const { return topDownAttackRange_; }
	bool ConsumeTopDownProjectileShot(Vector2& direction) {
		if (!topDownProjectileShotRequested_) {
			return false;
		}
		topDownProjectileShotRequested_ = false;
		direction = topDownAttackDirection_;
		return true;
	}

	// 👑【追加】コリジョン無効フラグを取得するゲッター関数
	bool IsCollisionDisabled() const { return isCollisionDisabled_; }

	void SetGameScene(GameScene* gameScene);
	void SetScale(float scale);
	void SetTopDownObstacles(const std::vector<AABB>* obstacles) { topDownObstacles_ = obstacles; }
	void SetTopDownFlowField(const TopDownFlowField* flowField) { topDownFlowField_ = flowField; }
	void SetTopDownChaseTarget(Player* target, float groundY) {
		topDownTarget_ = target;
		topDownGroundY_ = groundY;
		topDownChaseEnabled_ = true;
		worldTransform_.translation_.y = groundY;
	}
	// Stage 2 variants: 0=normal, 1=fast, 2=heavy.
	void SetTopDownArchetype(int archetype) {
		topDownArchetype_ = archetype;
		hitPoints_ = (archetype == 2) ? 15 : 3;
		topDownUsesProjectileAttack_ = false;
		if (archetype == 1) {
			topDownTint_ = {0.48f, 0.82f, 1.0f, 1.0f};
			topDownMoveSpeedMultiplier_ = 1.55f;
			topDownAttackCooldownDurationFrames_ = 112;
			topDownTackleSpeed_ = 0.36f;
			topDownAttackRange_ = 15.0f;
			topDownTelegraphDurationFrames_ = 34;
			SetScale(2.55f);
		} else if (archetype == 2) {
			topDownTint_ = {1.0f, 0.56f, 0.40f, 1.0f};
			topDownMoveSpeedMultiplier_ = 0.95f;
			topDownAttackCooldownDurationFrames_ = 140;
			topDownTackleSpeed_ = 0.62f;
			topDownAttackRange_ = 36.0f;
			topDownTelegraphDurationFrames_ = 48;
			topDownUsesProjectileAttack_ = true;
			SetScale(4.25f);
		} else {
			topDownTint_ = {1.0f, 1.0f, 1.0f, 1.0f};
			topDownMoveSpeedMultiplier_ = 1.0f;
			topDownAttackCooldownDurationFrames_ = 150;
			topDownTackleSpeed_ = 0.42f;
			topDownAttackRange_ = 12.0f;
			topDownTelegraphDurationFrames_ = 42;
			topDownUsesProjectileAttack_ = false;
			SetScale(3.0f);
		}
		topDownAttackCooldownFrames_ = topDownAttackCooldownDurationFrames_ / 2;
	}
	void SetGroundWalkingMapChipField(MapChipField* mapChipField, float modelBottomOffset) {
		groundMapChipField_ = mapChipField;
		groundModelBottomOffset_ = modelBottomOffset;
	}
	// 画面右側に固定して表示する仮ボスとして設定する。
	void SetAsScreenBoss(float scale);
	void SetScreenBossRotationY(float rotationY);
	void SetScreenBossBodyMotionEnabled(bool enabled);
	void SetScreenBossPosition(float screenX, float screenY);
	void SetScreenBossIntroMode(bool active);
	void SetScreenBossRoaring(bool roaring);
	void StartHurtAnimation();
	void StartDeathAnimation();

	private:
	// 各ビヘイビア（状態）ごとの初期化と更新関数
	void BehaviorRootInitialize();
	void BehaviorRootUpdate();

	void BehaviorDeathInitialize();
	void BehaviorDeathUpdate();

private:
	// ワールド変換データ
	WorldTransform worldTransform_;
	ObjectColor objectColor_;
	// モデルのポインタ
	Model* model_ = nullptr;
	// カメラのポインタ
	Camera* camera_ = nullptr;

	// 歩行の速さ（数値はステージに合わせて 0.05f など自由に調整してください）
	static inline const float kWalkSpeed = -0.05f;

		// 敵の移動速度や向き（必要に応じて調整してください）
	Vector3 velocity_ = {kWalkSpeed, 0.0f, 0.0f};

	// 最初の角度[度] (例: -20度傾ける)
	static inline const float kWalkMotionAngleStart = -10.0f;
	// 最後の角度[度] (例: 20度傾ける)
	static inline const float kWalkMotionAngleEnd = 30.0f;
	// アニメーションの周期となる時間[秒] (例: 0.5秒で1往復)
	static inline const float kWalkMotionTime = 0.5f;

	//アニメーションの経過時間タイマー
	float walkTimer_ = 0.0f;
	float hurtTimer_ = 0.0f;
	bool isHurtAnimating_ = false;

	// 👑デス演出のアニメーション用タイマー
	uint32_t deathTimer_ = 0;
	Vector3 deathStartScale_ = { 1.0f, 1.0f, 1.0f };
	float deathStartTranslationY_ = 0.0f;

	bool isDead_ = false;

	bool isCollisionDisabled_ = false;

	Behavior behavior_ = Behavior::kRoot;

	// 状態遷移のリクエストを保持する変数
	Behavior behaviorRequest_ = Behavior::kUnknown;
	
	GameScene* gameScene_ = nullptr;
	MapChipField* groundMapChipField_ = nullptr;
	float groundModelBottomOffset_ = 0.0f;
	bool isScreenBoss_ = false;
	float screenBossX_ = 0.78f;
	float screenBossY_ = -0.5f;
	float screenBossRotationY_ = -3.14159265f / 2.0f;
	bool screenBossBodyMotionEnabled_ = true;
	bool isScreenBossIntroMode_ = false;
	bool isScreenBossRoaring_ = false;
	Player* topDownTarget_ = nullptr;
	float topDownGroundY_ = 0.0f;
	bool topDownChaseEnabled_ = false;
	const std::vector<AABB>* topDownObstacles_ = nullptr;
	const TopDownFlowField* topDownFlowField_ = nullptr;
	bool topDownAttackTelegraph_ = false;
	int topDownAttackTimerFrames_ = 0;
	int topDownAttackCooldownFrames_ = 50;
	int topDownAttackCooldownDurationFrames_ = 150;
	int topDownTelegraphDurationFrames_ = 42;
	bool topDownAttackDashing_ = false;
	int topDownAttackDashFrames_ = 0;
	Vector2 topDownAttackDirection_{};
	bool topDownUsesProjectileAttack_ = false;
	bool topDownProjectileShotRequested_ = false;
	float topDownAttackRange_ = 12.0f;
	float topDownMoveSpeedMultiplier_ = 1.0f;
	float topDownTackleSpeed_ = 0.42f;
	int topDownArchetype_ = 0;
	int hitPoints_ = 1;
	Vector4 topDownTint_{1.0f, 1.0f, 1.0f, 1.0f};


};
