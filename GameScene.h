#pragma once
#include "KamataEngine.h"
#include <vector>
#include <list>
#include <memory>
#include <cstddef>
#include <string>
#include "Player.h"
#include"MapChipField.h"
#include "CameraController.h"
#include "Enemy.h"
#include "DeatParticles.h"
#include "TitleScene.h"
#include"Fade.h"
#include"HitEffect.h"
#include "ShieldEnemy.h"
#include "GuardEffect.h"
#include "EnemyBullet.h"
#include "Skydome.h"



KamataEngine::Matrix4x4 MakeAffineMatrix(const KamataEngine::Vector3& scale, const KamataEngine::Vector3& rotate, const KamataEngine::Vector3& translate);

class StageManager;

class GameScene {
public:
	struct ShopCheckpoint {
		bool available = false;
		int gold = 0;
		int skillUpgradeLevels[3] = {};
		int cooldownReductionLevel = 0;
		int maxHpUpgradeLevel = 0;
		int moveSpeedUpgradeLevel = 0;
		int moveSpeedSmallUpgradeLevel = 0;
		int level = 1;
		int experience = 0;
		int maxHp = Player::GetMaxHP();
		int hp = Player::GetMaxHP();
		int stageNumber = 1;
	};

	void Initialize();
	void Update();
	void Draw();
	~GameScene();

	//すべての当たり判定を管理する関数
	void CheckAllCollisions();

	void CreateHitEffect(const KamataEngine::Vector3& position, bool isBossDefeat = false);
	void CreateHitEffectAtContact(const KamataEngine::Vector3& attackCenter, const AABB& targetAabb, bool isBossDefeat = false);
	void CreateGuardEffect(const KamataEngine::Vector3& position);

	KamataEngine::Model* modelMap_ = nullptr;
	KamataEngine::Model* modelGround_ = nullptr;
	KamataEngine::Model* modelDirtBlock_ = nullptr;
	KamataEngine::Model* aramLaneModel_ = nullptr;
	KamataEngine::Model* modelPlayer_ = nullptr;
	KamataEngine::Model* modelPlayerBody_ = nullptr;
	KamataEngine::Model* modelPlayerLeftLeg_ = nullptr;
	KamataEngine::Model* modelPlayerRightLeg_ = nullptr;
	KamataEngine::Model* modelPlayerHammer_ = nullptr;
	KamataEngine::Model* modelHitEffect_ = nullptr;
	KamataEngine::Model* modelHitSpike_ = nullptr;
	KamataEngine::Model* modelHitStar_ = nullptr;
	KamataEngine::Model* modelGuardEffect_ = nullptr;
	KamataEngine::Sprite* bossTackleWarningSprite_ = nullptr;
	KamataEngine::Sprite* bossAttackAlertSprite_ = nullptr;

	Player* player_ = nullptr;
	//modelという空箱を作成↓〇
	Model* Playermodel = nullptr;

	Model* enemyModel_ = nullptr; // 敵のモデル
	Model* bossBodyModel_ = nullptr;
	Model* bossWingNxModel_ = nullptr;
	Model* bossWingPxModel_ = nullptr;
	WorldTransform independentWingNxTransform_;
	WorldTransform independentWingPxTransform_;
	float bossWingAnimationTime_ = 0.0f;
	Model* summonedEnemyModel_ = nullptr; // ボス召喚用スライムモデル
	std::list<Enemy*> enemies_;   // 敵のリスト
	Enemy* boss_ = nullptr;       // 画面右側に表示する仮ボス
	std::list<EnemyBullet*> enemyBullets_;
	KamataEngine::Model* modelBossBullet_ = nullptr;
	static inline constexpr int kBossMaxHp = 15;
	static inline constexpr int kBossPhaseMaxHp = 5;
	static inline constexpr int kBossPhaseTwoHp = 10;
	static inline constexpr int kBossPhaseThreeHp = 5;
	int bossHp_ = kBossMaxHp;
	bool bossHitThisAttack_ = false;
	int hitStopFrames_ = 0;
	float bossShotTimer_ = 0.0f;
	bool bossTelegraphActive_ = false;
	KamataEngine::Vector3 bossAttackDirection_{};
	float bossAttackLineLength_ = 0.0f;

	bool IsFinished() const { return finished_; }

	bool IsReloadRequested() const { return reloadRequested_; }
	
	void Initialize(StageManager* stageDataManager, const ShopCheckpoint* shopCheckpoint = nullptr);
	bool IsShopRestartRequested() const { return shopRestartRequested_; }
	ShopCheckpoint GetShopCheckpoint() const;

private:
	// 斜め見下ろしカメラを確認するためのプレイヤー単独表示モード。
	static inline constexpr bool kCameraOnlyView = true;
	enum class AramGateCinematicState { kIdle, kMovingToGate, kOpening, kReturningToPlayer };
	struct AramXpOrb {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor objectColor;
		float age = 0.0f;
	};
	struct AramProjectile {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor objectColor;
		KamataEngine::Vector3 direction{};
		float remainingDistance = 0.0f;
	};
	struct AramBossProjectile {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor objectColor;
		KamataEngine::Vector2 direction{};
		float age = 0.0f;
		bool isSlimeProjectile = false;
	};
	struct AramObstacle {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor objectColor;
		bool isRock = true;
	};
	struct AramShopFloorTile {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor objectColor;
	};

	void ChangePhase();
	void UpdateAramSolo();
	void DrawAramSolo();
	void SpawnStageOneEnemies();
	void SpawnStageTwoEnemies();
	void StartAramStageTwo();
	void StartAramBossStage();
	void UpdateAramBoss();
	void DamageAramBoss(int damage, const KamataEngine::Vector3& hitPosition);
	void CompleteAramBossPattern();
	void SpawnAramBossVolley();
	void UpdateAramBossProjectiles();
	void CreateAramObstacles();
	void CreateAramShopFloor();
	void UpdateAramGate();
	void UpdateAramFlowField();
	void UpdateAramPlayerAim();
	bool GetAramMouseGroundTarget(KamataEngine::Vector3& target) const;
	void UseAramSkill(int skillIndex);
	void ResolveAramAreaSkill(int skillIndex, const KamataEngine::Vector3& target, float radius);
	void UpdateAramShop();
	void DrawAramShop();
	void DrawAramText(const std::string& text, float x, float y, float scale = 1.0f);
	bool IsPlayerNearAramShop() const;
	void StartAramGateCinematic();
	void UpdateAramGateCamera();
	void SpawnAramXpOrb(const KamataEngine::Vector3& position);
	void TryFireAramProjectile();
	void UpdateAramProjectiles();
	void CheckAramSoloCollisions();
	void DrawAramHud();
	void DrawAramGameOver(bool gameClear = false);
	void InitializeForestBackground();
	void DrawForestBackground();
	void DrawSummonMagicCircles();
	struct SummonMagicCircle {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor objectColor;
		float age = 0.0f;
	};
	struct ForestBackgroundBlock {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor objectColor;
		float layoutX = 0.0f;
		float layoutY = 0.0f;
		float layoutWidth = 0.0f;
		float layoutHeight = 0.0f;
		float baseWorldX = 0.0f;
		float tileWorldWidth = 0.0f;
		float parallax = 0.0f;
		float worldZ = 0.0f;
		bool usesTreeModel = false;
		bool usesGrassModel = false;
		bool isBackgroundGround = false;
		bool isGroundTile = false;
	};

	void GenerateFieldObjects();
	void AppendGeneratedFieldColumns();
	void DrawBossIntroConcentrationLines();
	void DrawBossAttackTelegraph();
	void DrawBossTackleTelegraph();
	void UpdateBossAttack();
	void UpdateBossPhase();
	void SummonNormalEnemy(float screenX);
	void UpdateEnemyBullets();

	void GenerateEnemyFromMapChip(uint8_t subID, uint32_t xIndex, uint32_t yIndex);

	StageManager* stageManager_ = nullptr;

	uint32_t textureHandle_ = 0;
	uint32_t textureHandleWhite_ = 0;
	KamataEngine::Model* modelBlock_ = nullptr; // デバッグ用
	KamataEngine::Model* modelForestTree_ = nullptr;
	KamataEngine::Model* modelForestGrass_ = nullptr;
	KamataEngine::Model* modelSummonMagicCircle_ = nullptr;
	KamataEngine::Model* modelSkyDome_ = nullptr;
	KamataEngine::Model* aramCubeModel_ = nullptr;
	KamataEngine::Model* aramCoinModel_ = nullptr;
	KamataEngine::Model* aramRockModel_ = nullptr;
	KamataEngine::Model* aramProjectileModel_ = nullptr;
	KamataEngine::Model* aramPlayerProjectileModel_ = nullptr;
	KamataEngine::Model* aramSlimeProjectileModel_ = nullptr;
	KamataEngine::WorldTransform aramAttackRangeTransform_;
	KamataEngine::ObjectColor aramAttackRangeColor_;
	KamataEngine::Vector3 aramSkillVisualPosition_{};
	float aramSkillVisualRadius_ = 0.0f;
	float aramSkillVisualTimer_ = 0.0f;
	int aramSkillVisualIndex_ = -1;
	bool aramSkillPending_ = false;
	KamataEngine::Vector3 aramSkillPendingTarget_{};
	float aramSkillPendingRadius_ = 0.0f;
	float aramSkillPendingTimer_ = 0.0f;
	float aramSkillPendingDuration_ = 0.0f;
	Skydome* skydome_ = nullptr;

	std::vector<std::vector<KamataEngine::WorldTransform*>> worldTransformBlocks_;
	std::vector<std::unique_ptr<KamataEngine::WorldTransform>> aramLaneTiles_;
	std::vector<std::unique_ptr<AramXpOrb>> aramXpOrbs_;
	std::vector<std::unique_ptr<AramProjectile>> aramProjectiles_;
	std::vector<std::unique_ptr<AramBossProjectile>> aramBossProjectiles_;
	std::vector<std::unique_ptr<AramObstacle>> aramObstacles_;
	std::vector<std::unique_ptr<AramShopFloorTile>> aramShopFloorTiles_;
	std::vector<AABB> aramObstacleBounds_;
	TopDownFlowField aramEnemyFlowField_{};
	int aramFlowTargetCellX_ = -1;
	int aramFlowTargetCellZ_ = -1;
	KamataEngine::WorldTransform aramShopkeeperTransform_;
	KamataEngine::ObjectColor aramShopkeeperColor_;
	float aramElapsedTime_ = 0.0f;
	int aramLevel_ = 1;
	int aramExperience_ = 0;
	int aramExperienceToNext_ = 4;
	int aramGold_ = 0;
	int aramSkillUpgradeLevels_[3] = {};
	int aramCooldownReductionLevel_ = 0;
	int aramMaxHpUpgradeLevel_ = 0;
	int aramMoveSpeedUpgradeLevel_ = 0;
	int aramMoveSpeedSmallUpgradeLevel_ = 0;
	float aramSkillCooldowns_[3] = {};
	float aramNormalAttackCooldown_ = 0.0f;
	int aramShopSelection_ = 0;
	bool aramShopOpen_ = false;
	bool aramShopCheckpointAvailable_ = false;
	bool shopRestartRequested_ = false;
	bool aramResumeFromShop_ = false;
	int aramStageNumber_ = 1;
	bool aramBossActive_ = false;
	bool aramBossArenaWallsCreated_ = false;
	int aramBossHp_ = 0;
	static inline constexpr int kAramBossMaxHp = 270;
	KamataEngine::WorldTransform aramBossTransform_;
	KamataEngine::ObjectColor aramBossColor_;
	KamataEngine::WorldTransform aramBossCoreTransform_;
	KamataEngine::ObjectColor aramBossCoreColor_;
	KamataEngine::WorldTransform aramBossRockTransform_;
	KamataEngine::ObjectColor aramBossRockColor_;
	bool aramBossRockFallActive_ = false;
	float aramBossRockFallTimer_ = 0.0f;
	int aramBossPatternIndex_ = -1;
	int aramBossNextPatternIndex_ = 0;
	float aramBossPatternCooldown_ = 2.0f;
	float aramBossTelegraphTimer_ = 0.0f;
	float aramBossTackleDashTimer_ = 0.0f;
	int aramBossTacklesRemaining_ = 0;
	int aramBossVolleyShotsRemaining_ = 0;
	float aramBossVolleyTimer_ = 0.0f;
	KamataEngine::Vector3 aramBossAttackTarget_{};
	float aramBossClearTimer_ = 0.0f;
	bool aramBossVictory_ = false;
	int aramCheckpointStageNumber_ = 1;
	float aramStageBannerTimer_ = 0.0f;
	KamataEngine::Sprite* aramShopOverlaySprite_ = nullptr;
	KamataEngine::Sprite* aramShopPanelSprite_ = nullptr;
	KamataEngine::Sprite* aramShopCardSprites_[6] = {};
	KamataEngine::Sprite* aramShopItemIconSprites_[6] = {};
	KamataEngine::Sprite* aramShopItemNameSprites_[6] = {};
	KamataEngine::Sprite* aramShopItemDescriptionSprites_[6] = {};
	KamataEngine::Sprite* aramShopCoinSprite_ = nullptr;
	KamataEngine::Sprite* aramShopPriceCoinSprites_[6] = {};
	KamataEngine::Sprite* aramShopTitleSprite_ = nullptr;
	KamataEngine::Sprite* aramShopOwnedLabelSprite_ = nullptr;
	KamataEngine::Sprite* aramShopUpgradeLabelSprite_ = nullptr;
	KamataEngine::Sprite* aramShopMaxLabelSprite_ = nullptr;
	KamataEngine::Sprite* aramShopFullHpLabelSprite_ = nullptr;
	KamataEngine::Sprite* aramShopHelpSprite_ = nullptr;
	KamataEngine::Sprite* gameOverShadeSprite_ = nullptr;
	KamataEngine::Sprite* gameOverPanelSprite_ = nullptr;
	KamataEngine::Sprite* gameOverTitleSprite_ = nullptr;
	KamataEngine::Sprite* gameClearTitleSprite_ = nullptr;
	KamataEngine::Sprite* gameOverOptionSprites_[3] = {};
	KamataEngine::Sprite* gameOverSelectionSprite_ = nullptr;
	KamataEngine::Sprite* aramShopSelectionSprite_ = nullptr;
	KamataEngine::Sprite* aramHudPanelSprite_ = nullptr;
	KamataEngine::Sprite* aramShopArrowSprite_ = nullptr;
	KamataEngine::Sprite* aramShopSpacePromptSprite_ = nullptr;
	KamataEngine::Sprite* aramHudSkillSlotSprites_[3] = {};
	KamataEngine::Sprite* aramHudSkillIconSprites_[3] = {};
	KamataEngine::Sprite* aramHudSkillRechargeSprites_[3] = {};
	KamataEngine::Sprite* aramHudSkillTooltipSprites_[3] = {};
	KamataEngine::Sprite* aramEnemyCounterFrameSprite_ = nullptr;
	KamataEngine::Sprite* aramEnemyCounterPanelSprite_ = nullptr;
	KamataEngine::Sprite* aramEnemyCounterLabelSprite_ = nullptr;
	KamataEngine::Sprite* aramEnemyCounterDigitSprites_[3] = {};
	KamataEngine::Sprite* aramHudUpgradePips_[3][3] = {};
	uint32_t aramUiFontTexture_ = 0;
	std::vector<KamataEngine::Sprite*> aramUiTextSprites_;
	std::size_t aramUiTextIndex_ = 0;
	int aramStageEnemiesRemaining_ = 0;
	int aramGateObstacleIndex_ = -1;
	float aramGateAnimationTimer_ = 0.0f;
	bool aramGateOpening_ = false;
	bool aramGateOpen_ = false;
	AramGateCinematicState aramGateCinematicState_ = AramGateCinematicState::kIdle;
	float aramGateCameraTimer_ = 0.0f;
	KamataEngine::Vector3 aramGateCameraStart_{};
	KamataEngine::Vector3 aramGateCameraTarget_{};
	KamataEngine::Vector3 aramGateReturnCameraPosition_{};
	std::vector<std::unique_ptr<ForestBackgroundBlock>> forestBackgroundBlocks_;
	std::list<std::unique_ptr<SummonMagicCircle>> summonMagicCircles_;
	float forestBackgroundOriginCameraX_ = 0.0f;
	uint32_t generatedBlockColumnCount_ = 0;

	DeatParticles* deathParticles_ = nullptr;void GenerateEnemy(uint8_t subID, uint32_t xIndex, uint32_t yIndex);
	// --- プレイヤー用のワールド変換データを追加 ---
	KamataEngine::WorldTransform worldTransformPlayer_;

	KamataEngine::Camera camera_;

	// マップチップフィールド
	MapChipField* mapChipField_;

	// シールドエネミー専用モデルとリスト
	KamataEngine::Model* shieldEnemyModel_ = nullptr;
	std::list<ShieldEnemy*> shieldEnemies_;


	std::unique_ptr<CameraController> cameraController_;
	KamataEngine::Vector3 gameplayCameraPosition_{};
	KamataEngine::Vector3 introCameraPosition_{};
	float bossIntroTimer_ = 0.0f;
	enum class BossPhase { kPhaseOne, kTransition, kPhaseTwo, kPhaseThree };
	enum class BossTackleState { kWaiting, kTelegraph, kDashing, kReturning };
	BossPhase bossPhase_ = BossPhase::kPhaseOne;
	bool bossTransitionToPhaseThree_ = false;
	bool bossTransitionRoarStarted_ = false;
	static inline constexpr float kBossPhaseBarRefillDuration = 2.5f;
	BossTackleState bossTackleState_ = BossTackleState::kWaiting;
	float bossPhaseTimer_ = 0.0f;
	float bossSummonTimer_ = 0.0f;
	float bossSummonRoarTimer_ = 0.0f;
	float bossTackleTimer_ = 0.0f;
	float bossTackleStartX_ = 0.78f;
	float bossTackleStartY_ = -0.5f;
	float bossTackleTargetX_ = -0.8f;
	float bossTackleTargetY_ = -0.5f;
	bool bossTackleHitPlayer_ = false;
	AABB bossTacklePreviousAabb_{};
	bool bossTacklePreviousAabbValid_ = false;




	// ゲームのフェーズ（型）
	enum class Phase {
		kFadeIn, // フェードイン
		kBossIntroDrop,
		kBossIntroLand,
		kBossIntroRoar,
		kBossIntroCameraReturn,
		kPlay,  // ゲームプレイ
		kDeath, // デス演出
		kFadeOut, // フェードアウト
		kStageClear // ボス撃破後のクリア表示
	};

	// ゲームの現在フェーズ（変数）
	Phase phase_;

	bool finished_ = false;

	Fade* fade_ = nullptr;

	std::list<HitEffect*> hitEffects_;

	std::list<GuardEffect*> guardEffects_;

	// リロード要求フラグ
	bool reloadRequested_ = false;
	bool isPaused_ = false;
	int pauseMenuSelection_ = 0;
	KamataEngine::Sprite* pauseMenuSprites_[3] = {};
	KamataEngine::Sprite* bossNameSprite_ = nullptr;
	KamataEngine::Sprite* bossHpBarFrameSprite_ = nullptr;
	KamataEngine::Sprite* bossHpBarFillSprite_ = nullptr;
	KamataEngine::Sprite* dodgeCooldownFrameSprite_ = nullptr;
	KamataEngine::Sprite* dodgeCooldownBackSprite_ = nullptr;
	KamataEngine::Sprite* dodgeCooldownFillSprite_ = nullptr;
	static inline constexpr int kHudMaxHpIcons = 8;
	KamataEngine::Sprite* playerHpSprites_[kHudMaxHpIcons] = {};
	float elapsedGameplayTime_ = 0.0f;
	int clearMenuSelection_ = 0;
	KamataEngine::Sprite* clearMenuSprites_[2] = {};
	KamataEngine::Sprite* clearBackgroundShadeSprite_ = nullptr;
	KamataEngine::Sprite* clearTimeDigitSprites_[5] = {};
	KamataEngine::WorldTransform defeatedBossTransform_;

	KamataEngine::DebugCamera* debugCamera_ = nullptr;
	bool isDebugCameraActive_ = false;
};
