#include "GameScene.h"
#include "Math.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <functional>
#include <iterator>
#include <limits>
#include <numbers>
#include <queue>
#include <string>
#include "MapChipField.h"
#include "Collision.h"
#include "StageManager.h"
#include "UiSound.h"
#include "Bgm.h"
#include "HitSound.h"
#include "SkillSound.h"

using namespace KamataEngine;

// X軸・Y軸の両方の回転に対応したアフィン行列計算
Matrix4x4 MakeAffineMatrix(const KamataEngine::Vector3& scale, const KamataEngine::Vector3& rotate, const KamataEngine::Vector3& translate) {
	// X軸の回転
	float sinX = std::sin(rotate.x);
	float cosX = std::cos(rotate.x);

	// Y軸の回転
	float sinY = std::sin(rotate.y);
	float cosY = std::cos(rotate.y);

	// Z軸の回転
	float sinZ = std::sin(rotate.z);
	float cosZ = std::cos(rotate.z);

	Matrix4x4 result;

	// 👑【修正】X・Y・Z軸すべての回転（順序: X->Y->Z）とスケールを正しく合成した行列式
	result.m[0][0] = scale.x * (cosY * cosZ);
	result.m[0][1] = scale.x * (cosY * sinZ);
	result.m[0][2] = scale.x * (-sinY);
	result.m[0][3] = 0.0f;

	result.m[1][0] = scale.y * (sinX * sinY * cosZ - cosX * sinZ);
	result.m[1][1] = scale.y * (sinX * sinY * sinZ + cosX * cosZ);
	result.m[1][2] = scale.y * (sinX * cosY);
	result.m[1][3] = 0.0f;

	result.m[2][0] = scale.z * (cosX * sinY * cosZ + sinX * sinZ);
	result.m[2][1] = scale.z * (cosX * sinY * sinZ - sinX * cosZ);
	result.m[2][2] = scale.z * (cosX * cosY);
	result.m[2][3] = 0.0f;

	// 平行移動成分
	result.m[3][0] = translate.x;
	result.m[3][1] = translate.y;
	result.m[3][2] = translate.z;
	result.m[3][3] = 1.0f;

	return result;
}
void GameScene::Initialize(StageManager* stageDataManager, const ShopCheckpoint* shopCheckpoint) {
	StopTitleBgm();
	StartGameBgm();
	finished_ = false;
	reloadRequested_ = false;
	shopRestartRequested_ = false;
	aramResumeFromShop_ = shopCheckpoint && shopCheckpoint->available;
	aramShopCheckpointAvailable_ = aramResumeFromShop_;
	aramStageNumber_ = aramResumeFromShop_ ? (std::max)(1, shopCheckpoint->stageNumber) : 1;
	aramCheckpointStageNumber_ = aramStageNumber_;
	aramBossActive_ = false;
	aramBossArenaWallsCreated_ = false;
	aramBossHp_ = 0;
	aramBossPatternIndex_ = -1;
	aramBossNextPatternIndex_ = 0;
	aramBossPatternCooldown_ = 2.0f;
	aramBossTelegraphTimer_ = 0.0f;
	aramBossTackleDashTimer_ = 0.0f;
	aramBossTacklesRemaining_ = 0;
	aramBossClearTimer_ = 0.0f;
	aramBossVictory_ = false;
	aramBossProjectiles_.clear();
	aramStageBannerTimer_ = 0.0f;
	isPaused_ = false;
	pauseMenuSelection_ = 0;
	elapsedGameplayTime_ = 0.0f;
	clearMenuSelection_ = 0;
	defeatedBossTransform_.Initialize();

	stageManager_ = stageDataManager;
	bossHp_ = kBossMaxHp;
	bossPhase_ = BossPhase::kPhaseOne;
	bossTransitionToPhaseThree_ = false;
	bossPhaseTimer_ = 0.0f;
	bossSummonTimer_ = 0.0f;
	bossSummonRoarTimer_ = 0.0f;
	bossTackleState_ = BossTackleState::kWaiting;
	bossTackleTimer_ = 0.0f;
	bossTackleHitPlayer_ = false;

	// リソース読み込み
	textureHandle_ = TextureManager::Load("./Resources/block/block.png");
	textureHandleWhite_ = TextureManager::Load("./Resources/white1x1.png");
	aramUiFontTexture_ = TextureManager::Load("./Resources/ui_font/aram_font.png");
	aramUiTextSprites_.reserve(256);
	for (int i = 0; i < 256; ++i) {
		aramUiTextSprites_.push_back(Sprite::Create(aramUiFontTexture_, {0.0f, 0.0f}));
	}
	aramElapsedTime_ = 0.0f;
	aramLevel_ = 1;
	aramExperience_ = 0;
	aramExperienceToNext_ = 4;
	aramGold_ = 0;
	aramSkillUpgradeLevels_[0] = aramSkillUpgradeLevels_[1] = aramSkillUpgradeLevels_[2] = 0;
	aramCooldownReductionLevel_ = 0;
	aramMaxHpUpgradeLevel_ = 0;
	aramMoveSpeedUpgradeLevel_ = 0;
	aramMoveSpeedSmallUpgradeLevel_ = 0;
	aramSkillCooldowns_[0] = aramSkillCooldowns_[1] = aramSkillCooldowns_[2] = 0.0f;
	aramNormalAttackCooldown_ = 0.0f;
	aramShopSelection_ = 0;
	aramShopOpen_ = aramResumeFromShop_;
	aramGateAnimationTimer_ = 0.0f;
	aramGateOpening_ = false;
	aramGateOpen_ = false;
	aramGateCinematicState_ = AramGateCinematicState::kIdle;
	aramGateCameraTimer_ = 0.0f;
	aramFlowTargetCellX_ = -1;
	aramFlowTargetCellZ_ = -1;
	bossTackleWarningSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 0.18f}, {0.0f, 0.0f});
	bossAttackAlertSprite_ = Sprite::Create(TextureManager::Load("./Resources/boss_attack_alert.png"), {0.0f, 0.0f});
	pauseMenuSprites_[0] = Sprite::Create(TextureManager::Load("./Resources/pause_menu/pause_resume.png"), {0.0f, 0.0f});
	pauseMenuSprites_[1] = Sprite::Create(TextureManager::Load("./Resources/pause_menu/pause_restart.png"), {0.0f, 0.0f});
	pauseMenuSprites_[2] = Sprite::Create(TextureManager::Load("./Resources/pause_menu/pause_title.png"), {0.0f, 0.0f});
	bossNameSprite_ = Sprite::Create(TextureManager::Load("./Resources/boss_name.png"), {0.0f, 0.0f});
	bossHpBarFrameSprite_ = Sprite::Create(TextureManager::Load("./Resources/boss_hp_bar.png"), {0.0f, 0.0f});
	bossHpBarFillSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.9f, 0.08f, 0.13f, 1.0f}, {0.0f, 0.0f});
	const uint32_t heartTexture = TextureManager::Load("./Resources/heart.png");
	for (Sprite*& heartSprite : playerHpSprites_) {
		heartSprite = Sprite::Create(heartTexture, {0.0f, 0.0f});
	}
	dodgeCooldownFrameSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.12f, 0.36f, 0.18f, 1.0f}, {0.0f, 0.0f});
	dodgeCooldownBackSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.08f, 0.10f, 0.09f, 1.0f}, {0.0f, 0.0f});
	dodgeCooldownFillSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.20f, 0.85f, 0.32f, 1.0f}, {0.0f, 0.0f});
	clearMenuSprites_[0] = Sprite::Create(TextureManager::Load("./Resources/clear_menu/clear_retry_selected.png"), {0.0f, 0.0f});
	clearMenuSprites_[1] = Sprite::Create(TextureManager::Load("./Resources/clear_menu/clear_title_selected.png"), {0.0f, 0.0f});
	clearBackgroundShadeSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.35f}, {0.0f, 0.0f});
	aramShopOverlaySprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.015f, 0.025f, 0.035f, 0.78f}, {0.0f, 0.0f});
	aramShopPanelSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.035f, 0.12f, 0.15f, 0.98f}, {0.0f, 0.0f});
	for (Sprite*& card : aramShopCardSprites_) {
		card = Sprite::Create(0, {0.0f, 0.0f}, {0.10f, 0.14f, 0.16f, 1.0f}, {0.0f, 0.0f});
	}
	const uint32_t shopIconTextures[6] = {
		TextureManager::Load("./Resources/skill_icons/skill_q_guard.png"),
		TextureManager::Load("./Resources/skill_icons/skill_e_blast.png"),
		TextureManager::Load("./Resources/skill_icons/skill_r_meteor.png"),
		TextureManager::Load("./Resources/shop_icons/speed_boot.png"),
		TextureManager::Load("./Resources/shop_icons/cooldown.png"),
		TextureManager::Load("./Resources/shop_icons/potion.png")};
	const char* shopNamePaths[6] = {
		"./Resources/shop_icons/item_0.png", "./Resources/shop_icons/item_1.png",
		"./Resources/shop_icons/item_2.png", "./Resources/shop_icons/item_3.png",
		"./Resources/shop_icons/item_4.png", "./Resources/shop_icons/item_5.png"};
	const char* shopDescriptionPaths[6] = {
		"./Resources/shop_icons/desc_0.png", "./Resources/shop_icons/desc_1.png",
		"./Resources/shop_icons/desc_2.png", "./Resources/shop_icons/desc_3.png",
		"./Resources/shop_icons/desc_4.png", "./Resources/shop_icons/desc_5.png"};
	for (int i = 0; i < 6; ++i) {
		aramShopItemIconSprites_[i] = Sprite::Create(shopIconTextures[i], {0.0f, 0.0f});
		aramShopItemNameSprites_[i] = Sprite::Create(TextureManager::Load(shopNamePaths[i]), {0.0f, 0.0f});
		aramShopItemDescriptionSprites_[i] = Sprite::Create(TextureManager::Load(shopDescriptionPaths[i]), {0.0f, 0.0f});
	}
	aramShopCoinSprite_ = Sprite::Create(TextureManager::Load("./Resources/shop_icons/coin_ui.png"), {0.0f, 0.0f});
	for (Sprite*& priceCoin : aramShopPriceCoinSprites_) {
		priceCoin = Sprite::Create(TextureManager::Load("./Resources/shop_icons/coin_ui.png"), {0.0f, 0.0f});
	}
	aramShopTitleSprite_ = Sprite::Create(TextureManager::Load("./Resources/shop_icons/title.png"), {0.0f, 0.0f});
	aramShopOwnedLabelSprite_ = Sprite::Create(TextureManager::Load("./Resources/shop_icons/owned.png"), {0.0f, 0.0f});
	aramShopUpgradeLabelSprite_ = Sprite::Create(TextureManager::Load("./Resources/shop_icons/upgrade.png"), {0.0f, 0.0f});
	aramShopMaxLabelSprite_ = Sprite::Create(TextureManager::Load("./Resources/shop_icons/max.png"), {0.0f, 0.0f});
	aramShopFullHpLabelSprite_ = Sprite::Create(TextureManager::Load("./Resources/shop_icons/full_hp.png"), {0.0f, 0.0f});
	aramShopHelpSprite_ = Sprite::Create(TextureManager::Load("./Resources/shop_icons/help.png"), {0.0f, 0.0f});
	gameOverShadeSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.78f}, {0.0f, 0.0f});
	gameOverPanelSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.035f, 0.075f, 0.11f, 0.98f}, {0.0f, 0.0f});
	gameOverTitleSprite_ = Sprite::Create(TextureManager::Load("./Resources/game_over/gameover_title.png"), {0.0f, 0.0f});
	gameClearTitleSprite_ = Sprite::Create(TextureManager::Load("./Resources/game_over/gameclear_title.png"), {0.0f, 0.0f});
	gameOverOptionSprites_[0] = Sprite::Create(TextureManager::Load("./Resources/game_over/restart.png"), {0.0f, 0.0f});
	gameOverOptionSprites_[1] = Sprite::Create(TextureManager::Load("./Resources/game_over/shop.png"), {0.0f, 0.0f});
	gameOverOptionSprites_[2] = Sprite::Create(TextureManager::Load("./Resources/game_over/title.png"), {0.0f, 0.0f});
	gameOverSelectionSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.94f, 0.68f, 0.22f, 1.0f}, {0.0f, 0.0f});
	aramShopSelectionSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.95f, 0.70f, 0.20f, 0.95f}, {0.0f, 0.0f});
	aramShopArrowSprite_ = Sprite::Create(TextureManager::Load("./Resources/ui_font/shop_arrow.png"), {0.0f, 0.0f});
	aramShopSpacePromptSprite_ = Sprite::Create(TextureManager::Load("./Resources/ui_font/space_key.png"), {0.0f, 0.0f});
	aramHudPanelSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.025f, 0.035f, 0.055f, 0.92f}, {0.0f, 0.0f});
	aramEnemyCounterFrameSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.98f, 0.71f, 0.25f, 1.0f}, {0.0f, 0.0f});
	aramEnemyCounterPanelSprite_ = Sprite::Create(0, {0.0f, 0.0f}, {0.025f, 0.04f, 0.065f, 0.98f}, {0.0f, 0.0f});
	aramEnemyCounterLabelSprite_ = Sprite::Create(TextureManager::Load("./Resources/ui_font/enemy_remaining_label.png"), {0.0f, 0.0f});
	const uint32_t enemyCounterDigitsTexture = TextureManager::Load("./Resources/ui_font/enemy_counter_digits.png");
	for (Sprite*& digitSprite : aramEnemyCounterDigitSprites_) {
		digitSprite = Sprite::Create(enemyCounterDigitsTexture, {0.0f, 0.0f});
	}
	for (Sprite*& slot : aramHudSkillSlotSprites_) {
		slot = Sprite::Create(0, {0.0f, 0.0f}, {0.075f, 0.095f, 0.13f, 0.98f}, {0.0f, 0.0f});
	}
	const char* aramSkillIconPaths[3] = {
		"./Resources/skill_icons/skill_q_guard.png",
		"./Resources/skill_icons/skill_e_blast.png",
		"./Resources/skill_icons/skill_r_meteor.png"};
	for (int i = 0; i < 3; ++i) {
		const uint32_t iconTexture = TextureManager::Load(aramSkillIconPaths[i]);
		aramHudSkillIconSprites_[i] = Sprite::Create(iconTexture, {0.0f, 0.0f});
		aramHudSkillRechargeSprites_[i] = Sprite::Create(iconTexture, {0.0f, 0.0f});
		for (int pip = 0; pip < 3; ++pip) {
			aramHudUpgradePips_[i][pip] = Sprite::Create(0, {0.0f, 0.0f}, {0.92f, 0.68f, 0.25f, 1.0f}, {0.0f, 0.0f});
		}
	}
	const char* aramSkillTooltipPaths[3] = {
		"./Resources/skill_icons/tooltip_q.png",
		"./Resources/skill_icons/tooltip_e.png",
		"./Resources/skill_icons/tooltip_r.png"};
	for (int i = 0; i < 3; ++i) {
		aramHudSkillTooltipSprites_[i] = Sprite::Create(TextureManager::Load(aramSkillTooltipPaths[i]), {0.0f, 0.0f});
	}
	const uint32_t clearDigitsTexture = TextureManager::Load("./Resources/clear_menu/clear_time_digits.png");
	for (Sprite*& digitSprite : clearTimeDigitSprites_) {
		digitSprite = Sprite::Create(clearDigitsTexture, {0.0f, 0.0f});
	}
	modelBlock_ = Model::Create();
	modelForestTree_ = Model::CreateFromOBJ("ForestTreeColor", true);
	modelForestGrass_ = Model::CreateFromOBJ("ForestGrassColor", true);
	// 葉の色を緑に保つため、背景木の葉マテリアルだけ色を調整する。
	if (modelForestTree_) {
		for (const auto& mesh : modelForestTree_->GetMeshes()) {
			Material* material = mesh->GetMaterial();
			if (!material) {
				continue;
			}
			if (material->name_ == "LeafDark") {
				material->diffuse_ = {0.18f, 0.88f, 0.18f};
				material->ambient_ = {0.12f, 0.36f, 0.12f};
			} else if (material->name_ == "LeafMid") {
				material->diffuse_ = {0.26f, 1.0f, 0.20f};
				material->ambient_ = {0.16f, 0.46f, 0.12f};
			} else if (material->name_ == "LeafLight") {
				material->diffuse_ = {0.36f, 1.0f, 0.22f};
				material->ambient_ = {0.22f, 0.52f, 0.14f};
			} else {
				continue;
			}
			material->Update();
		}
	}
	modelSummonMagicCircle_ = Model::CreateFromOBJ("magic_circle", true);
	modelSkyDome_ = Model::CreateFromOBJ("SkyDome", true);
	skydome_ = new Skydome();
	skydome_->Initialize(modelSkyDome_);

	// カメラの初期化
	camera_.Initialize();
	camera_.farZ = 1000.0f;

	camera_.translation_ = {-10.0f, -10.0f, -100.0f};

	// デバッグカメラ
	debugCamera_ = new DebugCamera(1280, 720);

	// --- マップチップフィールドの生成とCSV読み込み ---
	// マップチップフィールドの生成
	mapChipField_ = new MapChipField();

	// 現在のステージデータを取得する
	const StageData& stageData = stageManager_->GetCurrentStageData();

	// ステージファイルパスの生成
	std::string stageFileName = "Resources/block/" + stageData.name + ".csv";

	// ステージファイルの読み込み
	mapChipField_->LoadMapChipCsv(stageFileName);


	// モデル読み込み
	modelMap_ = Model::CreateFromOBJ("block", true);
	aramLaneModel_ = Model::CreateFromOBJ("arena_floor", true);
	aramCubeModel_ = Model::CreateFromOBJ("wood_block", true);
	aramCoinModel_ = Model::CreateFromOBJ("coin", true);
	aramRockModel_ = Model::CreateFromOBJ("rock_block", true);
	aramProjectileModel_ = Model::CreateSphere();
	aramPlayerProjectileModel_ = Model::CreateFromOBJ("hammer_rock_projectile", true);
	aramSlimeProjectileModel_ = Model::CreateFromOBJ("slime_water_projectile", true);
	aramAttackRangeTransform_.Initialize();
	aramAttackRangeColor_.Initialize();
	aramAttackRangeColor_.SetColor({1.0f, 0.03f, 0.02f, 0.28f});
	modelBossBullet_ = Model::CreateFromOBJ("boss_bullet", true);
	modelGround_ = Model::CreateFromOBJ("forest_ground", true);
	modelDirtBlock_ = Model::CreateFromOBJ("dirt_block", true);
	modelPlayer_ = Model::CreateFromOBJ("player", true);
	modelPlayerBody_ = Model::CreateFromOBJ("player_body", true);
	modelPlayerLeftLeg_ = Model::CreateFromOBJ("player_left_leg", true);
	modelPlayerRightLeg_ = Model::CreateFromOBJ("player_right_leg", true);
	modelPlayerHammer_ = Model::CreateFromOBJ("player_hammer", true);

	modelHitEffect_ = KamataEngine::Model::CreateFromOBJ("particle", true);
	modelHitSpike_ = KamataEngine::Model::CreateFromOBJ("hit_spike", true);
	modelHitStar_ = KamataEngine::Model::CreateFromOBJ("hit_star", true);
	HitEffect::SetModel(modelHitEffect_);
	HitEffect::SetSpikeModel(modelHitSpike_);
	HitEffect::SetStarModel(modelHitStar_);
	HitEffect::SetCamera(&camera_);

	modelGuardEffect_ = Model::CreateFromOBJ("baria", true);
	GuardEffect::SetModel(modelGuardEffect_);
	GuardEffect::SetCamera(&camera_);

	// "enemy" フォルダから OBJ モデルを生成（テクスチャ読み込みも有効に）
	enemyModel_ = Model::CreateFromOBJ("enemy", true);
	bossBodyModel_ = Model::CreateFromOBJ("boss_body", true);
	bossWingNxModel_ = Model::CreateFromOBJ("boss_wing_nx", true);
	bossWingPxModel_ = Model::CreateFromOBJ("boss_wing_px", true);
	independentWingNxTransform_.Initialize();
	independentWingPxTransform_.Initialize();
	summonedEnemyModel_ = Model::CreateFromOBJ("slime", true);

	// "shieldenemy" フォルダから OBJ モデルを生成
	shieldEnemyModel_ = Model::CreateFromOBJ("shieldEnemy", true);

	// --- 表示ブロックの生成 (ここが重要！) ---
	// 以前の (i+j)%2 のループは消して、この一行にまとめます
	GenerateFieldObjects();
	// 横幅300、奥行き440。奥行きを中心に全体を縮小。
	if (aramLaneModel_) {
	// 小さな床タイルを千枚以上描くと、一部のGPUドライバーで描画中に落ちるため、
	// 面積を保ったまま20単位のタイルへまとめる。
	constexpr int kArenaTileCountX = 10;
	constexpr int kArenaTileCountZ = 15;
	constexpr float kTileLength = 30.0f;
		aramLaneTiles_.reserve(kArenaTileCountX * kArenaTileCountZ);
		for (int z = 0; z < kArenaTileCountZ; ++z) {
			for (int x = 0; x < kArenaTileCountX; ++x) {
				auto tile = std::make_unique<WorldTransform>();
				tile->Initialize();
				tile->scale_ = {kTileLength, 1.0f, kTileLength};
				tile->translation_ = {
					(static_cast<float>(x) - (kArenaTileCountX - 1) * 0.5f) * kTileLength,
					0.0f,
					(static_cast<float>(z) - (kArenaTileCountZ - 1) * 0.5f) * kTileLength};
				UpdateWorldTransform(*tile);
				aramLaneTiles_.push_back(std::move(tile));
			}
		}
	}
	CreateAramObstacles();
	CreateAramShopFloor();
	if (!aramResumeFromShop_) {
		SpawnStageOneEnemies();
	} else {
		aramStageEnemiesRemaining_ = 0;
		aramGold_ = shopCheckpoint->gold;
		for (int i = 0; i < 3; ++i) {
			aramSkillUpgradeLevels_[i] = shopCheckpoint->skillUpgradeLevels[i];
		}
		aramCooldownReductionLevel_ = shopCheckpoint->cooldownReductionLevel;
		aramMaxHpUpgradeLevel_ = shopCheckpoint->maxHpUpgradeLevel;
		aramMoveSpeedUpgradeLevel_ = shopCheckpoint->moveSpeedUpgradeLevel;
		aramMoveSpeedSmallUpgradeLevel_ = 0;
		aramLevel_ = shopCheckpoint->level;
		aramExperience_ = shopCheckpoint->experience;
		if (player_) {
			player_->IncreaseMaxHP((std::max)(0, shopCheckpoint->maxHp - Player::GetMaxHP()));
			player_->SetCurrentHP(shopCheckpoint->hp);
			player_->SetTopDownAttackReachBonus(static_cast<float>(aramLevel_ - 1) * 0.65f);
			player_->SetTopDownMoveSpeedMultiplier(1.0f + aramMoveSpeedUpgradeLevel_ * 0.10f);
		}
		aramGateOpen_ = true;
		aramGateOpening_ = false;
		aramGateCinematicState_ = AramGateCinematicState::kIdle;
		if (aramGateObstacleIndex_ >= 0) {
			auto& gate = *aramObstacles_[static_cast<size_t>(aramGateObstacleIndex_)];
			gate.worldTransform.translation_.y += 27.0f;
			UpdateWorldTransform(gate.worldTransform);
			AABB& gateBounds = aramObstacleBounds_[static_cast<size_t>(aramGateObstacleIndex_)];
			gateBounds.min.y = gate.worldTransform.translation_.y - 9.0f;
			gateBounds.max.y = gate.worldTransform.translation_.y + 9.0f;
		}
	}
	aramShopkeeperTransform_.Initialize();
	aramShopkeeperTransform_.scale_ = {4.2f, 4.2f, 4.2f};
	aramShopkeeperTransform_.translation_ = {0.0f, 1.5f, 172.2f};
	aramShopkeeperColor_.Initialize();
	aramShopkeeperColor_.SetColor({1.0f, 0.88f, 0.55f, 1.0f});
	UpdateWorldTransform(aramShopkeeperTransform_);


	assert(modelMap_);
	assert(modelGround_);
	assert(modelDirtBlock_);
	Playermodel = modelMap_;

	cameraController_ = std::make_unique<CameraController>();
	cameraController_->Initialize(&camera_);
	cameraController_->SetHorizontalFollowEnabled(true);
	cameraController_->SetScrollSpeed(0.0f);
	player_->SetAutoRunSpeed(0.0f);


	if (kCameraOnlyView) {
		// 左右の画面端が床の外へ出ないよう、端の岩壁が画面端に来る位置でカメラを止める。
		CameraController::Rect followBounds;
		followBounds.left = -37.5f;
		followBounds.right = 37.5f;
		followBounds.bottom = -195.6f;
		followBounds.top = aramResumeFromShop_ ? 235.0f : 157.8f;
		cameraController_->SetFollowBounds(followBounds);
	}


	// --- スライド：カメラコントローラの初期化手順 ---
	// 3. 追従対象をセット（Playerのポインタを渡す）
	cameraController_->SetTarget(player_);
	// 4. リセット（瞬間合わせ）
	cameraController_->Reset();
	gameplayCameraPosition_ = camera_.translation_;
	if (!kCameraOnlyView) {
		InitializeForestBackground();
	}

	// ボスは専用の胴体モデルを使い、画面上の右側に固定する。
	Vector3 bossPosition = player_->GetWorldPosition();
	boss_ = new Enemy();
	// boss.objは使わず、胴体モデルをEnemy本体として使う。左右の羽は描画時に別モデルで重ねる。
	boss_->Initialize(bossBodyModel_, &camera_, bossPosition);
	boss_->SetAsScreenBoss(8.0f);
	// ボス本体の通常時の縦揺れを止める。
	boss_->SetScreenBossBodyMotionEnabled(false);
	// 専用ボスモデルは左右に羽が広がる向きなので、画面正面向きで表示する。
	 boss_->SetScreenBossRotationY(-std::numbers::pi_v<float> / 2.0f);
	boss_->Update(); // 初回描画より前に画面右側へ移動しておく。
	// 開始時はカメラをボスに正対させ、画面中央へ寄せる。
	const Vector3 bossWorldPosition = boss_->GetWorldPosition();
	introCameraPosition_ = gameplayCameraPosition_;
	introCameraPosition_.x = bossWorldPosition.x;
	introCameraPosition_.y = bossWorldPosition.y;
	camera_.translation_ = introCameraPosition_;
	camera_.UpdateMatrix();
	skydome_->Update(camera_.translation_);
	boss_->SetScreenBossIntroMode(true);
	boss_->SetScreenBossPosition(0.72f, 1.15f); // 右上から登場
	boss_->Update();

	fade_ = new Fade();
	fade_->Initialize();

	// まずはボス登場演出を見せる。
	phase_ = Phase::kFadeIn;
	fade_->Start(Fade::Status::kFadeIn, 1.0f); // 1秒かけて画面を明るくする
	if (kCameraOnlyView) {
		phase_ = Phase::kPlay;
	}
}





void GameScene::Update() {
	if (kCameraOnlyView) {
		UpdateAramSolo();
		return;
	}

	if (isPaused_) {
		if (Input::GetInstance()->TriggerKey(DIK_ESCAPE)) {
			isPaused_ = false;
			return;
		}
		if (Input::GetInstance()->TriggerKey(DIK_W)) {
			pauseMenuSelection_ = (pauseMenuSelection_ + 2) % 3;
			PlayUiCursorMoveSound();
		} else if (Input::GetInstance()->TriggerKey(DIK_S)) {
			pauseMenuSelection_ = (pauseMenuSelection_ + 1) % 3;
			PlayUiCursorMoveSound();
		}
		if (Input::GetInstance()->TriggerKey(DIK_RETURN) || Input::GetInstance()->TriggerKey(DIK_SPACE)) {
			PlayUiConfirmSound();
			switch (pauseMenuSelection_) {
			case 0:
				isPaused_ = false;
				break;
			case 1:
				reloadRequested_ = true;
				break;
			case 2:
				finished_ = true;
				break;
			}
		}
		return;
	}
	if (phase_ == Phase::kPlay && Input::GetInstance()->TriggerKey(DIK_ESCAPE)) {
		isPaused_ = true;
		pauseMenuSelection_ = 0;
		return;
	}
	if (phase_ == Phase::kStageClear) {
		if (aramBossVictory_) {
			if (Input::GetInstance()->TriggerKey(DIK_RETURN) || Input::GetInstance()->TriggerKey(DIK_SPACE)) {
				PlayUiConfirmSound();
				finished_ = true;
			}
			return;
		}
		if (Input::GetInstance()->TriggerKey(DIK_W) || Input::GetInstance()->TriggerKey(DIK_S)) {
			clearMenuSelection_ = (clearMenuSelection_ + 1) % 2;
			PlayUiCursorMoveSound();
		}
		if (Input::GetInstance()->TriggerKey(DIK_RETURN) || Input::GetInstance()->TriggerKey(DIK_SPACE)) {
			PlayUiConfirmSound();
			if (clearMenuSelection_ == 0) {
				reloadRequested_ = true;
			} else {
				finished_ = true;
			}
		}
		return;
	}
	if (phase_ == Phase::kPlay) {
		elapsedGameplayTime_ += 1.0f / 60.0f;
	}
	for (const std::unique_ptr<SummonMagicCircle>& circlePointer : summonMagicCircles_) {
		SummonMagicCircle& circle = *circlePointer;
		circle.age += 1.0f;
		const float appear = (std::clamp)(circle.age / 12.0f, 0.0f, 1.0f);
		const float appearEase = appear * appear * (3.0f - 2.0f * appear);
		const float fade = (std::clamp)((72.0f - circle.age) / 20.0f, 0.0f, 1.0f);
		circle.worldTransform.scale_.x = 5.0f * appearEase;
		circle.worldTransform.scale_.y = 1.75f * appearEase;
		circle.worldTransform.matWorld_ = MakeAffineMatrix(circle.worldTransform.scale_, circle.worldTransform.rotation_, circle.worldTransform.translation_);
		circle.worldTransform.TransferMatrix();
		circle.objectColor.SetColor({1.0f, 1.0f, 1.0f, fade});
	}
	summonMagicCircles_.remove_if(
		[](const std::unique_ptr<SummonMagicCircle>& circle) { return circle->age >= 72.0f; });
	// ヒットストップ中はゲーム世界を止め、ヒットエフェクトだけを進める。
	if (phase_ == Phase::kPlay && hitStopFrames_ > 0) {
		--hitStopFrames_;
		for (HitEffect* effect : hitEffects_) {
			effect->Update();
		}
		cameraController_->UpdateShake();
		if (skydome_) {
			skydome_->Update(camera_.translation_);
		}
		return;
	}

	switch (phase_) {
	case Phase::kFadeIn:
		// ● フェードイン中はフェードの更新を行う
		if (fade_) {
			fade_->Update();

			// ● フェードイン中にフェードが終わったら次のフェーズ（None）に切り替える
			if (fade_->IsFinished()) {
				phase_ = Phase::kBossIntroDrop;
				bossIntroTimer_ = 0.0f;
			}
		}
		break;

	case Phase::kBossIntroDrop: {
		bossIntroTimer_ += 1.0f / 60.0f;
		const float t = (std::min)(bossIntroTimer_ / 0.9f, 1.0f);
		const float easedT = t * t * (3.0f - 2.0f * t);
		boss_->SetScreenBossPosition(0.72f * (1.0f - easedT), 1.15f * (1.0f - easedT));
		if (t >= 1.0f) {
			boss_->SetScreenBossPosition(0.0f, 0.0f);
			phase_ = Phase::kBossIntroLand;
			bossIntroTimer_ = 0.0f;
			cameraController_->StartShake(20, 0.8f);
		}
		break;
	}

	case Phase::kBossIntroLand: {
		bossIntroTimer_ += 1.0f / 60.0f;
		const float t = (std::min)(bossIntroTimer_ / 0.28f, 1.0f);
		const float bounce = std::sin(t * std::numbers::pi_v<float>) * 0.06f;
		boss_->SetScreenBossPosition(0.0f, bounce);
		cameraController_->UpdateShake();
		if (t >= 1.0f) {
			boss_->SetScreenBossPosition(0.0f, 0.0f);
			boss_->SetScreenBossRoaring(true);
			PlayBossRoarSound();
			phase_ = Phase::kBossIntroRoar;
			bossIntroTimer_ = 0.0f;
			cameraController_->StartShake(24, 0.28f);
		}
		break;
	}

	case Phase::kBossIntroRoar:
		bossIntroTimer_ += 1.0f / 60.0f;
		cameraController_->UpdateShake();
		if (bossIntroTimer_ >= 1.8f) {
			phase_ = Phase::kBossIntroCameraReturn;
			bossIntroTimer_ = 0.0f;
			boss_->SetScreenBossRoaring(false);
			boss_->SetScreenBossIntroMode(false);
		}
		break;

	case Phase::kBossIntroCameraReturn: {
		bossIntroTimer_ += 1.0f / 60.0f;
		const float t = (std::min)(bossIntroTimer_ / 0.75f, 1.0f);
		const float easedT = t * t * (3.0f - 2.0f * t);
		camera_.translation_.x = introCameraPosition_.x + (gameplayCameraPosition_.x - introCameraPosition_.x) * easedT;
		camera_.translation_.y = introCameraPosition_.y + (gameplayCameraPosition_.y - introCameraPosition_.y) * easedT;
		boss_->SetScreenBossPosition(0.78f * easedT, -0.5f * easedT);
		if (t >= 1.0f) {
			boss_->SetScreenBossPosition(0.78f, -0.5f);
			player_->SetAutoRunSpeed(0.0f);
			elapsedGameplayTime_ = 0.0f;
			phase_ = Phase::kPlay;
		}
		break;
	}



	case Phase::kPlay: //  通常のゲームプレイ中の処理

		// Playerの更新
		if (player_) {
			const bool phaseTransitionActive = bossPhase_ == BossPhase::kTransition;
			player_->SetControlsLocked(phaseTransitionActive);
			cameraController_->SetTransitionScrollLock(phaseTransitionActive);
			player_->Update();
		}

		UpdateBossAttack();
		UpdateEnemyBullets();

		// 移動が終わった後に、当たり判定を呼び出す！
		CheckAllCollisions();
		if (!player_->IsSpinAttacking()) {
			bossHitThisAttack_ = false;
		}

		// ブロックの行列更新
		for (auto& line : worldTransformBlocks_) {
			for (auto& block : line) {
				if (block == nullptr)
					continue;
				if (std::fabs(block->translation_.x - camera_.translation_.x) > 100.0f)
					continue;
				UpdateWorldTransform(*block);
			}
		}

		if (player_->IsDead()) {
			// 死亡演出フェーズに切り替え
			phase_ = Phase::kDeath;

			// 自キャラの座標を取得
			const WorldTransform& deathPlayerTransform = player_->GetWorldTransform();
			delete deathParticles_;
			deathParticles_ = new DeatParticles();
			deathParticles_->Initialize(modelPlayer_, modelHitEffect_, &camera_, deathPlayerTransform);

		}

		break;

	case Phase::kDeath: //  プレイヤーがやられた時の演出処理

		// デスパーティクル（爆発）だけを更新する
		if (deathParticles_) {
			deathParticles_->Update();
		}

		if (deathParticles_ && deathParticles_->IsFinished()) {
			phase_ = Phase::kFadeOut;

			if (fade_) {
				fade_->Start(Fade::Status::kFadeOut, 1.0f); // 1秒かけて暗くする
			}
		}

		break;

		case Phase::kFadeOut:
		// ● フェードアウト中はフェードの更新を行う
		if (fade_) {
			fade_->Update();

				// ● フェードアウト中にフェードが終わったらゲームシーンを終了する
			if (fade_->IsFinished()) {
				finished_ = true;
			}

		}
		break;
	}



	#ifdef _DEBUG
	if (phase_ == Phase::kPlay && Input::GetInstance()->TriggerKey(DIK_SPACE)) {
		isDebugCameraActive_ = !isDebugCameraActive_;
	}
	#endif

		// 敵の更新
	for (Enemy* enemy : enemies_) {
		enemy->Update();
		Vector2 projectileDirection{};
		if (phase_ == Phase::kPlay && enemy->ConsumeTopDownProjectileShot(projectileDirection)) {
			const Vector3 enemyPosition = enemy->GetWorldPosition();
			const Vector3 projectilePosition{enemyPosition.x, enemyPosition.y + 1.0f, enemyPosition.z};
			constexpr float kLargeSlimeProjectileSpeed = 0.42f;
			const Vector3 projectileVelocity{
				projectileDirection.x * kLargeSlimeProjectileSpeed,
				0.0f,
				projectileDirection.y * kLargeSlimeProjectileSpeed};
			EnemyBullet* projectile = new EnemyBullet();
			projectile->Initialize(modelBossBullet_, &camera_, mapChipField_, projectilePosition, projectileVelocity);
			enemyBullets_.push_back(projectile);
		}
	}

	//シールドの敵の更新
	for (ShieldEnemy* shieldEnemy : shieldEnemies_) {
		shieldEnemy->Update();
	}

	for (HitEffect* effect : hitEffects_) {
		effect->Update(); // 1つずつ順番に動かす
	}

	hitEffects_.remove_if([](HitEffect* hitEffect) {
		if (hitEffect->IsDead()) {
			delete hitEffect; // メモリを解放（消滅）
			return true;      // リストから削除する
		}
		return false;
	});

	enemies_.remove_if([](Enemy* enemy) {
		if (enemy->IsDead()) { // 👈 先ほど Enemy.h に作った関数
			delete enemy;      // メモリから消す
			return true;       // リストから削除する
		}
		return false; // 生きているので残す
	});

	// シールドエネミーのリストから削除する処理
	shieldEnemies_.remove_if([](ShieldEnemy* shieldEnemy) {
		if (shieldEnemy->IsDead()) {
			delete shieldEnemy;
			return true;
		}
		return false;
	});

	// 👑 hitEffects_ の更新ループの下あたりに追加
	for (GuardEffect* effect : guardEffects_) {
		effect->Update();
	}

	// 👑 デスフラグが立ったガードエフェクトを削除
	guardEffects_.remove_if([](GuardEffect* effect) {
		if (effect->IsDead()) { // コピー元にIsDead関数がある前提です
			delete effect;
			return true;
		}
		return false;
	});


	for (std::vector<WorldTransform*>& worldTransformBlockLine : worldTransformBlocks_) {
		for (WorldTransform* worldTransformBlock : worldTransformBlockLine) {
			// 穴あき（nullptr）の場所は飛ばす
			if (worldTransformBlock == nullptr)
				continue;

			worldTransformBlock->matWorld_ = MakeAffineMatrix(worldTransformBlock->scale_, worldTransformBlock->rotation_, worldTransformBlock->translation_);
			worldTransformBlock->TransferMatrix();
		}
	}


	if (isDebugCameraActive_) {
		debugCamera_->Update();
		camera_.matView = debugCamera_->GetCamera().matView;

		camera_.matProjection = debugCamera_->GetCamera().matProjection;

		camera_.TransferMatrix();
	} else {
		camera_.UpdateMatrix();
	}

		// 登場演出中はカメラ追従と強制スクロールを止める。
	const bool isBossIntro = phase_ == Phase::kFadeIn || phase_ == Phase::kBossIntroDrop ||
		phase_ == Phase::kBossIntroLand || phase_ == Phase::kBossIntroRoar || phase_ == Phase::kBossIntroCameraReturn;
	if (!isBossIntro) {
		cameraController_->Update();
	}
	if (phase_ == Phase::kPlay) {
		UpdateBossPhase();
	}
	if (boss_) {
		boss_->Update();
		bossWingAnimationTime_ += 1.0f / 60.0f;
	}
	if (skydome_) {
		skydome_->Update(camera_.translation_);
	}
	if (phase_ == Phase::kPlay && boss_ && bossHp_ <= 0 && boss_->IsDead()) {
		StopGameBgm();
		PlayResultSound();
		phase_ = Phase::kStageClear;
		clearMenuSelection_ = 0;
		const WorldTransform& bossTransform = boss_->GetWorldTransform();
		defeatedBossTransform_.scale_ = {bossTransform.scale_.x * 1.2f, bossTransform.scale_.y * 0.32f, bossTransform.scale_.z * 1.2f};
		defeatedBossTransform_.rotation_ = {0.0f, -std::numbers::pi_v<float> / 2.0f, 0.0f};
		defeatedBossTransform_.translation_ = bossTransform.translation_;
		defeatedBossTransform_.translation_.y -= 2.8f;
		defeatedBossTransform_.matWorld_ = MakeAffineMatrix(defeatedBossTransform_.scale_, defeatedBossTransform_.rotation_, defeatedBossTransform_.translation_);
		defeatedBossTransform_.TransferMatrix();
	}
}

void GameScene::Draw() {
	Model::PreDraw(Model::CullingMode::kNone);
	PrimitiveDrawer* primitiveDrawer = PrimitiveDrawer::GetInstance();
	primitiveDrawer->Reset();
	primitiveDrawer->SetCamera(&camera_);
	if (kCameraOnlyView) {
		DrawAramSolo();
		Model::PostDraw();
		if (aramBossVictory_ && phase_ == Phase::kStageClear) {
			DrawAramGameOver(true);
		} else {
			DrawAramHud();
		}
		if (aramShopOpen_) {
			DrawAramShop();
		}
		if (isPaused_) {
			Sprite* pauseSprite = pauseMenuSprites_[pauseMenuSelection_];
			if (pauseSprite) {
				const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
				const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
				pauseSprite->SetPosition({0.0f, 0.0f});
				pauseSprite->SetSize({screenWidth, screenHeight});
				Sprite::PreDraw();
				pauseSprite->Draw();
				Sprite::PostDraw();
			}
		} else if (phase_ == Phase::kStageClear && !aramBossVictory_) {
			Sprite* clearSprite = clearMenuSprites_[clearMenuSelection_];
			if (clearSprite) {
				const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
				const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
				clearSprite->SetPosition({0.0f, 0.0f});
				clearSprite->SetSize({screenWidth, screenHeight});
				Sprite::PreDraw();
				clearSprite->Draw();
				Sprite::PostDraw();
			}
		} else if (phase_ == Phase::kDeath) {
			DrawAramGameOver();
		}
		return;
	}

	// カメラと戦闘の確認用に環境モデルだけを隠す。
	// マップデータ、敵、攻撃、衝突判定の更新処理はそのまま残す。
	// Playerの描画
	if (phase_ != Phase::kDeath && phase_ != Phase::kFadeOut) {
		if (player_) {
			player_->Draw(&camera_);
		}
	}

	for (Enemy* enemy : enemies_) {
		enemy->Draw(&camera_);
	}
	if (boss_ && !boss_->IsDead()) {
		const WorldTransform& bossTransform = boss_->GetWorldTransform();
		boss_->Draw(&camera_);
		const float flapCycle = std::fmod(bossWingAnimationTime_ * 1.1f, 1.0f);
		constexpr float kUpperWingHold = 0.12f;
		const float flapPhase = flapCycle < kUpperWingHold ? 0.0f : (flapCycle - kUpperWingHold) / (1.0f - kUpperWingHold);
		// 上限位置で少し静止させ、そこから下降・上昇する。上限を越えて振らない。
		const float flapProgress = 0.5f - 0.5f * std::cos(flapPhase * 2.0f * std::numbers::pi_v<float>);
		const float flapAngle = flapProgress * 1.57f;
		auto drawBossWing = [&](Model* wingModel, WorldTransform& wingTransform, const Vector3& localOffset, float direction) {
			if (!wingModel) {
				return;
			}
			wingTransform.scale_ = bossTransform.scale_;
			wingTransform.scale_.x *= 1.5f;
			// NX (画面右側) は先端をカメラと反対へ向けるため、X方向を反転する。
			if (direction < 0.0f) {
				wingTransform.scale_.x *= -1.0f;
			}
			const float yaw = bossTransform.rotation_.y;
			// 画面右側のNXは、モデルの奥行き成分に負けないよう横振りを大きくして右へ寄せる。
			const float horizontalSwing = flapProgress * (direction < 0.0f ? 1.0f : 0.35f);
			const float wingYaw = (direction > 0.0f ? yaw + std::numbers::pi_v<float> : yaw) + horizontalSwing;
			// NXはX反転しているので、左右とも同じ負角で回すと羽先が下へ向かう。
			const float flap = -flapAngle;
			// 羽の付け根をローカルZ軸で回してから、ボスの向きを適用する。
			const Matrix4x4 attachmentBasis = MakeAffineMatrix(bossTransform.scale_, { 0.0f, yaw, 0.0f }, {});
			const Vector3 worldOffset = {
				localOffset.x * attachmentBasis.m[0][0] + localOffset.y * attachmentBasis.m[1][0] + localOffset.z * attachmentBasis.m[2][0],
				localOffset.x * attachmentBasis.m[0][1] + localOffset.y * attachmentBasis.m[1][1] + localOffset.z * attachmentBasis.m[2][1],
				localOffset.x * attachmentBasis.m[0][2] + localOffset.y * attachmentBasis.m[1][2] + localOffset.z * attachmentBasis.m[2][2],
			};
			wingTransform.rotation_ = { 0.0f, wingYaw, flap };
			wingTransform.translation_ = {
				bossTransform.translation_.x + worldOffset.x,
				bossTransform.translation_.y + worldOffset.y,
				bossTransform.translation_.z + worldOffset.z,
			};

			// ボスの向きを適用して羽をZ軸方向へ広げ、ローカルZ軸回転で羽先を上下させる。
			const float cosYaw = std::cos(wingYaw);
			const float sinYaw = std::sin(wingYaw);
			const float cosFlap = std::cos(flap);
			const float sinFlap = std::sin(flap);
			Matrix4x4& world = wingTransform.matWorld_;
			world.m[0][0] = wingTransform.scale_.x * cosFlap * cosYaw;
			world.m[0][1] = wingTransform.scale_.x * sinFlap;
			world.m[0][2] = -wingTransform.scale_.x * cosFlap * sinYaw;
			world.m[0][3] = 0.0f;
			world.m[1][0] = -wingTransform.scale_.y * sinFlap * cosYaw;
			world.m[1][1] = wingTransform.scale_.y * cosFlap;
			world.m[1][2] = wingTransform.scale_.y * sinFlap * sinYaw;
			world.m[1][3] = 0.0f;
			world.m[2][0] = wingTransform.scale_.z * sinYaw;
			world.m[2][1] = 0.0f;
			world.m[2][2] = wingTransform.scale_.z * cosYaw;
			world.m[2][3] = 0.0f;
			world.m[3][0] = wingTransform.translation_.x;
			world.m[3][1] = wingTransform.translation_.y;
			world.m[3][2] = wingTransform.translation_.z;
			world.m[3][3] = 1.0f;
			wingTransform.TransferMatrix();
			wingModel->Draw(wingTransform, camera_);
		};
		drawBossWing(bossWingNxModel_, independentWingNxTransform_, { -0.24f, 0.08f, -0.18f }, -1.0f);
		drawBossWing(bossWingPxModel_, independentWingPxTransform_, { 0.24f, 0.08f, -0.18f }, 1.0f);
	}
	if (phase_ == Phase::kStageClear && bossBodyModel_) {
		bossBodyModel_->Draw(defeatedBossTransform_, camera_);
	}
	if (phase_ == Phase::kStageClear) {
		if (bossWingNxModel_) { bossWingNxModel_->Draw(independentWingNxTransform_, camera_); }
		if (bossWingPxModel_) { bossWingPxModel_->Draw(independentWingPxTransform_, camera_); }
	}

	for (EnemyBullet* bullet : enemyBullets_) {
		bullet->Draw();
	}

	// 👑【追加】シールドエネミーの描画
	for (ShieldEnemy* shieldEnemy : shieldEnemies_) {
		shieldEnemy->Draw(&camera_);
	}

	for (HitEffect* effect : hitEffects_) {
		effect->Draw(); // 1つずつ順番に画面に描画する
	}

	for (GuardEffect* effect : guardEffects_) {
		effect->Draw();
	}

	if (deathParticles_) {
		deathParticles_->Draw(&camera_);
	}
	// 画面演出はImGuiではなくゲーム本体の3Dラインとして描く。
	// Releaseでも同じ描画経路を通る。
	if (phase_ == Phase::kBossIntroRoar) {
		DrawBossIntroConcentrationLines();
	}
	if (phase_ == Phase::kPlay) {
		DrawBossAttackTelegraph();
	}

	Model::PostDraw();
	if (phase_ == Phase::kPlay) {
		DrawBossTackleTelegraph();
	}

	if (phase_ == Phase::kFadeIn || phase_ == Phase::kFadeOut) {
		if (fade_) {
			fade_->Draw();
		}
	}

	if (!isPaused_ && phase_ == Phase::kPlay && player_) {
		const int currentHp = (std::clamp)(player_->GetHP(), 0, player_->GetCurrentMaxHP());
		Sprite::PreDraw();
		for (int i = 0; i < player_->GetCurrentMaxHP(); ++i) {
			Sprite* heart = playerHpSprites_[i];
			if (!heart) {
				continue;
			}
			heart->SetPosition({24.0f + i * 44.0f, 188.0f});
			heart->SetSize({40.0f, 40.0f});
			heart->SetColor(i < currentHp ? Vector4{1.0f, 1.0f, 1.0f, 1.0f} : Vector4{0.28f, 0.28f, 0.34f, 0.85f});
			heart->Draw();
		}
		if (dodgeCooldownFrameSprite_ && dodgeCooldownBackSprite_ && dodgeCooldownFillSprite_) {
			constexpr float barX = 24.0f;
			constexpr float barY = 236.0f;
			constexpr float barWidth = 240.0f;
			constexpr float barHeight = 18.0f;
			constexpr float inset = 3.0f;
			dodgeCooldownFrameSprite_->SetPosition({barX, barY});
			dodgeCooldownFrameSprite_->SetSize({barWidth, barHeight});
			dodgeCooldownFrameSprite_->Draw();
			dodgeCooldownBackSprite_->SetPosition({barX + inset, barY + inset});
			dodgeCooldownBackSprite_->SetSize({barWidth - inset * 2.0f, barHeight - inset * 2.0f});
			dodgeCooldownBackSprite_->Draw();
			const float fillRatio = (std::clamp)(player_->GetDodgeCooldownRatio(), 0.0f, 1.0f);
			if (fillRatio > 0.0f) {
				dodgeCooldownFillSprite_->SetPosition({barX + inset, barY + inset});
				dodgeCooldownFillSprite_->SetSize({(barWidth - inset * 2.0f) * fillRatio, barHeight - inset * 2.0f});
				dodgeCooldownFillSprite_->Draw();
			}
		}
		Sprite::PostDraw();
	}
	if (phase_ == Phase::kPlay && boss_ && bossHpBarFrameSprite_ && bossHpBarFillSprite_) {
		const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
		const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
		const float scale = (std::min)(screenWidth / 1280.0f, screenHeight / 720.0f);
		const float barWidth = 720.0f * scale;
		const float barHeight = 56.0f * scale;
		const float barX = (screenWidth - barWidth) * 0.5f;
		const float barY = 60.0f * scale + (screenHeight - 720.0f * scale) * 0.5f;
		const float nameWidth = 410.0f * scale;
		const float nameHeight = 44.0f * scale;
		const float nameX = (screenWidth - nameWidth) * 0.5f;
		const float viewportOffsetY = (screenHeight - 720.0f * scale) * 0.5f;
		if (bossNameSprite_) {
			bossNameSprite_->SetPosition({nameX, 8.0f * scale + viewportOffsetY});
			bossNameSprite_->SetSize({nameWidth, nameHeight});
		}
		int currentPhaseHp = 0;
		switch (bossPhase_) {
		case BossPhase::kPhaseOne:
			currentPhaseHp = bossHp_ - kBossPhaseTwoHp;
			break;
		case BossPhase::kPhaseTwo:
			currentPhaseHp = bossHp_ - kBossPhaseThreeHp;
			break;
		case BossPhase::kPhaseThree:
			currentPhaseHp = bossHp_;
			break;
		case BossPhase::kTransition:
			currentPhaseHp = 0;
			break;
		}
		currentPhaseHp = (std::clamp)(currentPhaseHp, 0, kBossPhaseMaxHp);
		float fillRatio = static_cast<float>(currentPhaseHp) / static_cast<float>(kBossPhaseMaxHp);
		if (bossPhase_ == BossPhase::kTransition) {
			fillRatio = bossTransitionRoarStarted_ ? 1.0f :
				(std::clamp)(bossPhaseTimer_ / kBossPhaseBarRefillDuration, 0.0f, 1.0f);
			const float easedProgress = 1.0f - (1.0f - fillRatio) * (1.0f - fillRatio) * (1.0f - fillRatio);
			fillRatio = easedProgress;
		}
		const float fillWidth = (barWidth - 68.0f * scale) * fillRatio;
		bossHpBarFrameSprite_->SetPosition({barX, barY});
		bossHpBarFrameSprite_->SetSize({barWidth, barHeight});
		Sprite::PreDraw();
		if (bossNameSprite_) { bossNameSprite_->Draw(); }
		bossHpBarFrameSprite_->Draw();
		if (fillWidth > 0.0f) {
			bossHpBarFillSprite_->SetPosition({barX + 34.0f * scale, barY + 10.0f * scale});
			bossHpBarFillSprite_->SetSize({fillWidth, 36.0f * scale});
			bossHpBarFillSprite_->Draw();
		}
		Sprite::PostDraw();
	}
	const bool bossAttackAlertVisible = bossTelegraphActive_ ||
		((bossPhase_ == BossPhase::kPhaseTwo || bossPhase_ == BossPhase::kPhaseThree) &&
			bossTackleState_ == BossTackleState::kTelegraph);
	if (phase_ == Phase::kPlay && !isPaused_ && boss_ && !boss_->IsDead() &&
		bossAttackAlertVisible && bossAttackAlertSprite_) {
		const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
		const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
		const Vector3 bossPosition = boss_->GetWorldPosition();
		const float depth = bossPosition.z - camera_.translation_.z;
		const float projectionScaleX = camera_.matProjection.m[0][0];
		const float projectionScaleY = camera_.matProjection.m[1][1];
		if (screenWidth > 0.0f && screenHeight > 0.0f && depth > 0.001f &&
			projectionScaleX > 0.0f && projectionScaleY > 0.0f) {
			const AABB bossBounds = boss_->GetAABB();
			const float ndcX = (bossPosition.x - camera_.translation_.x) * projectionScaleX / depth;
			const float headNdcY = (bossBounds.max.y + 0.75f - camera_.translation_.y) * projectionScaleY / depth;
			const float headScreenX = (ndcX + 1.0f) * 0.5f * screenWidth;
			const float headScreenY = (1.0f - headNdcY) * 0.5f * screenHeight;
			const float iconSize = 72.0f * (std::min)(screenWidth / 1280.0f, screenHeight / 720.0f);
			const float iconX = (std::clamp)(headScreenX - iconSize * 0.5f, 8.0f, screenWidth - iconSize - 8.0f);
			const float iconY = (std::clamp)(headScreenY - iconSize, 8.0f, screenHeight - iconSize - 8.0f);
			bossAttackAlertSprite_->SetPosition({iconX, iconY});
			bossAttackAlertSprite_->SetSize({iconSize, iconSize});
			Sprite::PreDraw();
			bossAttackAlertSprite_->Draw();
			Sprite::PostDraw();
		}
	}
	if (phase_ == Phase::kStageClear && clearMenuSprites_[clearMenuSelection_]) {
		const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
		const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
		Sprite* clearMenu = clearMenuSprites_[clearMenuSelection_];
		const float scale = (std::min)(screenWidth / 1280.0f, screenHeight / 720.0f);
		const float menuWidth = 665.0f * scale;
		const float menuHeight = 550.0f * scale;
		const Vector2 menuPosition = {(screenWidth - menuWidth) * 0.5f, (screenHeight - menuHeight) * 0.5f};
		if (clearBackgroundShadeSprite_) {
			clearBackgroundShadeSprite_->SetPosition({0.0f, 0.0f});
			clearBackgroundShadeSprite_->SetSize({screenWidth, screenHeight});
		}
		clearMenu->SetTextureRect({50.0f, 110.0f}, {665.0f, 550.0f});
		clearMenu->SetPosition(menuPosition);
		clearMenu->SetSize({menuWidth, menuHeight});
		Sprite::PreDraw();
		if (clearBackgroundShadeSprite_) { clearBackgroundShadeSprite_->Draw(); }
		clearMenu->Draw();
		const int totalSeconds = static_cast<int>(elapsedGameplayTime_);
		const int minutes = (std::min)(totalSeconds / 60, 99);
		const int seconds = totalSeconds % 60;
		const int digits[5] = {minutes / 10, minutes % 10, 10, seconds / 10, seconds % 10};
		const float positions[5] = {542.0f, 590.0f, 638.0f, 666.0f, 714.0f};
		for (int i = 0; i < 5; ++i) {
			Sprite* digit = clearTimeDigitSprites_[i];
			if (!digit) {
				continue;
			}
			digit->SetTextureRect({static_cast<float>(digits[i] * 48), 0.0f}, {48.0f, 72.0f});
			digit->SetPosition({positions[i] * scale + (screenWidth - 1280.0f * scale) * 0.5f, 312.0f * scale + (screenHeight - 720.0f * scale) * 0.5f});
			digit->SetSize({(i == 2 ? 20.0f : 42.0f) * scale, 60.0f * scale});
			digit->Draw();
		}
		Sprite::PostDraw();
	}
	if (isPaused_) {
		Sprite* pauseSprite = pauseMenuSprites_[pauseMenuSelection_];
		if (pauseSprite) {
			const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
			const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
			pauseSprite->SetPosition({0.0f, 0.0f});
			pauseSprite->SetSize({screenWidth, screenHeight});
			Sprite::PreDraw();
			pauseSprite->Draw();
			Sprite::PostDraw();
		}
	}
}

void GameScene::UpdateAramSolo() {
	if (isPaused_) {
		if (Input::GetInstance()->TriggerKey(DIK_ESCAPE)) {
			isPaused_ = false;
			return;
		}
		if (Input::GetInstance()->TriggerKey(DIK_W) || Input::GetInstance()->TriggerKey(DIK_UP)) {
			pauseMenuSelection_ = (pauseMenuSelection_ + 2) % 3;
			PlayUiCursorMoveSound();
		} else if (Input::GetInstance()->TriggerKey(DIK_S) || Input::GetInstance()->TriggerKey(DIK_DOWN)) {
			pauseMenuSelection_ = (pauseMenuSelection_ + 1) % 3;
			PlayUiCursorMoveSound();
		}
		if (Input::GetInstance()->TriggerKey(DIK_RETURN) || Input::GetInstance()->TriggerKey(DIK_SPACE)) {
			PlayUiConfirmSound();
			if (pauseMenuSelection_ == 0) {
				isPaused_ = false;
			} else if (pauseMenuSelection_ == 1) {
				reloadRequested_ = true;
			} else {
				finished_ = true;
			}
		}
		return;
	}

	if (phase_ == Phase::kDeath) {
		const float width = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
		const float height = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
		const float optionX = width * 0.30f;
		const float optionY = height * 0.44f;
		const float optionWidth = width * 0.40f;
		const float optionHeight = height * 0.095f;
		const float optionGap = height * 0.025f;
		const Vector2 mouse = Input::GetInstance()->GetMousePosition();
		bool mouseOnOption = false;
		for (int i = 0; i < 3; ++i) {
			const float y = optionY + i * (optionHeight + optionGap);
			if (mouse.x >= optionX && mouse.x <= optionX + optionWidth && mouse.y >= y && mouse.y <= y + optionHeight) {
				clearMenuSelection_ = i;
				mouseOnOption = true;
			}
		}
		if (Input::GetInstance()->TriggerKey(DIK_W) || Input::GetInstance()->TriggerKey(DIK_UP)) {
			clearMenuSelection_ = (clearMenuSelection_ + 2) % 3;
			PlayUiCursorMoveSound();
		} else if (Input::GetInstance()->TriggerKey(DIK_S) || Input::GetInstance()->TriggerKey(DIK_DOWN)) {
			clearMenuSelection_ = (clearMenuSelection_ + 1) % 3;
			PlayUiCursorMoveSound();
		}
		const bool confirm = Input::GetInstance()->TriggerKey(DIK_RETURN) ||
			Input::GetInstance()->TriggerKey(DIK_SPACE) || (mouseOnOption && Input::GetInstance()->IsTriggerMouse(0));
		if (confirm) {
			if (clearMenuSelection_ == 0) {
				PlayUiConfirmSound();
				reloadRequested_ = true;
			} else if (clearMenuSelection_ == 1) {
				if (aramShopCheckpointAvailable_) {
					PlayUiConfirmSound();
					shopRestartRequested_ = true;
					reloadRequested_ = true;
				} else {
					PlayUiCursorMoveSound();
				}
			} else {
				PlayUiConfirmSound();
				finished_ = true;
			}
		}
		return;
	}
	if (phase_ == Phase::kStageClear) {
		if (aramBossVictory_) {
			if (Input::GetInstance()->TriggerKey(DIK_RETURN) || Input::GetInstance()->TriggerKey(DIK_SPACE)) {
				PlayUiConfirmSound();
				finished_ = true;
			}
			return;
		}
		if (Input::GetInstance()->TriggerKey(DIK_W) || Input::GetInstance()->TriggerKey(DIK_S)) {
			clearMenuSelection_ = (clearMenuSelection_ + 1) % 2;
			PlayUiCursorMoveSound();
		}
		if (Input::GetInstance()->TriggerKey(DIK_RETURN) || Input::GetInstance()->TriggerKey(DIK_SPACE)) {
			PlayUiConfirmSound();
			if (clearMenuSelection_ == 0) {
				reloadRequested_ = true;
			} else {
				finished_ = true;
			}
		}
		return;
	}
	if (Input::GetInstance()->TriggerKey(DIK_9) && aramStageNumber_ != 3) {
		StartAramBossStage();
		return;
	}
	if (aramShopOpen_) {
		UpdateAramShop();
		return;
	}
	aramStageBannerTimer_ = (std::max)(0.0f, aramStageBannerTimer_ - 1.0f / 60.0f);
	if (Input::GetInstance()->TriggerKey(DIK_ESCAPE)) {
		isPaused_ = true;
		pauseMenuSelection_ = 0;
		return;
	}
	if (!player_) {
		return;
	}
	if (aramGateOpen_ && IsPlayerNearAramShop() && Input::GetInstance()->TriggerKey(DIK_SPACE)) {
		aramShopOpen_ = true;
		aramShopCheckpointAvailable_ = true;
		aramShopSelection_ = 0;
		return;
	}

	aramElapsedTime_ += 1.0f / 60.0f;
	for (float& cooldown : aramSkillCooldowns_) {
		cooldown = (std::max)(0.0f, cooldown - 1.0f / 60.0f);
	}
	aramNormalAttackCooldown_ = (std::max)(0.0f, aramNormalAttackCooldown_ - 1.0f / 60.0f);
	aramSkillVisualTimer_ = (std::max)(0.0f, aramSkillVisualTimer_ - 1.0f / 60.0f);
	const bool gateCinematicActive = aramGateCinematicState_ != AramGateCinematicState::kIdle;
	player_->SetControlsLocked(gateCinematicActive);
	player_->SetAutoRunSpeed(0.0f);
	if (!gateCinematicActive) {
		UpdateAramPlayerAim();
		player_->Update();
	}
	if (aramSkillPending_) {
		aramSkillPendingTimer_ = (std::max)(0.0f, aramSkillPendingTimer_ - 1.0f / 60.0f);
		if (aramSkillPendingTimer_ <= 0.0f) {
			aramSkillPending_ = false;
			aramSkillVisualTimer_ = 0.65f;
			ResolveAramAreaSkill(aramSkillVisualIndex_, aramSkillPendingTarget_, aramSkillPendingRadius_);
		}
	}
	if (player_->IsDead()) {
		StopGameBgm();
		PlayGameOverSound();
		phase_ = Phase::kDeath;
		clearMenuSelection_ = 0;
		return;
	}
	if (!gateCinematicActive) {
		if (Input::GetInstance()->TriggerKey(DIK_Q)) {
			UseAramSkill(0);
		}
		if (Input::GetInstance()->TriggerKey(DIK_E)) {
			UseAramSkill(1);
		}
		if (Input::GetInstance()->TriggerKey(DIK_R)) {
			UseAramSkill(2);
		}
		// E/Rの起動フレームにもスキル状態を先に反映し、そのフレームの通常弾を止める。
		TryFireAramProjectile();
	}

	UpdateAramFlowField();
	for (Enemy* enemy : enemies_) {
		enemy->Update();
		// このゲームシーンは通常のEnemyBullet更新経路を通らないため、大型スライム弾を専用リストへ移す。
		Vector2 shotDirection{};
		if (enemy->ConsumeTopDownProjectileShot(shotDirection) && aramSlimeProjectileModel_) {
			const Vector3 enemyPosition = enemy->GetWorldPosition();
			auto projectile = std::make_unique<AramBossProjectile>();
			projectile->worldTransform.Initialize();
			projectile->worldTransform.scale_ = {2.4f, 2.4f, 2.4f};
			projectile->worldTransform.translation_ = {enemyPosition.x, 1.5f, enemyPosition.z};
			projectile->direction = shotDirection;
			projectile->isSlimeProjectile = true;
			projectile->objectColor.Initialize();
			projectile->objectColor.SetColor({1.0f, 1.0f, 1.0f, 1.0f});
			UpdateWorldTransform(projectile->worldTransform);
			aramBossProjectiles_.push_back(std::move(projectile));
		}
	}
	if (aramBossActive_) {
		UpdateAramBoss();
	}
	UpdateAramBossProjectiles();
	UpdateAramProjectiles();
	UpdateAramGate();
	CheckAramSoloCollisions();

	for (auto it = aramXpOrbs_.begin(); it != aramXpOrbs_.end();) {
		AramXpOrb& orb = **it;
		orb.age += 1.0f / 60.0f;
		orb.worldTransform.translation_.y = 0.65f + std::sin(orb.age * 4.0f) * 0.16f;
		orb.worldTransform.rotation_.y += 1.2f / 60.0f;
		UpdateWorldTransform(orb.worldTransform);
		const Vector3 playerPosition = player_->GetWorldPosition();
		const float dx = playerPosition.x - orb.worldTransform.translation_.x;
		const float dz = playerPosition.z - orb.worldTransform.translation_.z;
		const float distanceSquared = dx * dx + dz * dz;
		if (distanceSquared <= 4.0f * 4.0f) {
			// コインは敵に攻撃を当てた時ではなく、落としたコインを拾った時に加算する。
			aramGold_ += 10;
			PlayCoinPickupSound();
			++aramExperience_;
			if (aramExperience_ >= aramExperienceToNext_) {
				aramExperience_ -= aramExperienceToNext_;
				++aramLevel_;
				aramExperienceToNext_ += 2;
				player_->SetTopDownAttackReachBonus(static_cast<float>(aramLevel_ - 1) * 0.65f);
				player_->RestoreOneHP();
			}
			it = aramXpOrbs_.erase(it);
		} else {
			// 近くに落ちたコインはプレイヤーへ滑らかに吸い寄せる。
			constexpr float kCoinAttractionRadius = 18.0f;
			if (distanceSquared <= kCoinAttractionRadius * kCoinAttractionRadius) {
				const float distance = std::sqrt(distanceSquared);
				if (distance > 0.001f) {
					const float step = (std::min)(distance, 0.42f + distance * 0.055f);
					orb.worldTransform.translation_.x += dx / distance * step;
					orb.worldTransform.translation_.z += dz / distance * step;
					UpdateWorldTransform(orb.worldTransform);
				}
			}
			++it;
		}
	}

	for (HitEffect* effect : hitEffects_) {
		effect->Update();
	}
	hitEffects_.remove_if([](HitEffect* effect) {
		if (effect->IsDead()) {
			delete effect;
			return true;
		}
		return false;
	});
	enemies_.remove_if([](Enemy* enemy) {
		if (enemy->IsDead()) {
			delete enemy;
			return true;
		}
		return false;
	});
	if (aramGateCinematicState_ == AramGateCinematicState::kIdle) {
		if (cameraController_) {
			cameraController_->Update();
		}
	} else {
		UpdateAramGateCamera();
	}
	if (skydome_) {
		skydome_->Update(camera_.translation_);
	}
}

void GameScene::SpawnStageOneEnemies() {
	if (!player_ || !summonedEnemyModel_) {
		return;
	}
	const Vector3 spawnPositions[] = {
		{-110.0f, 1.0f, -325.0f}, {0.0f, 1.0f, -335.0f}, {110.0f, 1.0f, -325.0f},
		{-95.0f, 1.0f, -270.0f}, {10.0f, 1.0f, -260.0f}, {100.0f, 1.0f, -280.0f},
		{-120.0f, 1.0f, -210.0f}, {-10.0f, 1.0f, -185.0f}, {120.0f, 1.0f, -200.0f},
		{-100.0f, 1.0f, -135.0f}, {20.0f, 1.0f, -130.0f}, {100.0f, 1.0f, -120.0f},
		{-90.0f, 1.0f, -75.0f}, {25.0f, 1.0f, -70.0f}, {85.0f, 1.0f, 20.0f},
	};
	constexpr float kArenaHorizontalScale = 0.83f;
	constexpr float kArenaVerticalScale = 0.6f;
	for (const Vector3& spawnPosition : spawnPositions) {
		auto* enemy = new Enemy();
		const Vector3 scaledSpawnPosition = {spawnPosition.x * kArenaHorizontalScale, spawnPosition.y, spawnPosition.z * kArenaVerticalScale};
		enemy->Initialize(summonedEnemyModel_, &camera_, scaledSpawnPosition);
		enemy->SetScale(3.0f);
		enemy->SetTopDownChaseTarget(player_, 1.0f);
		enemy->SetTopDownArchetype(0);
		enemy->SetTopDownObstacles(&aramObstacleBounds_);
		enemy->SetTopDownFlowField(&aramEnemyFlowField_);
		enemy->SetGameScene(this);
		enemies_.push_back(enemy);
	}
	aramStageEnemiesRemaining_ = static_cast<int>(std::size(spawnPositions));
}

void GameScene::SpawnStageTwoEnemies() {
	if (!player_ || !summonedEnemyModel_) {
		return;
	}
	// 同じアリーナに24体を配置。青は俊敏、橙は大型の弾攻撃型。
	const Vector3 spawnPositions[] = {
		{-145.0f, 1.0f, -330.0f}, {-75.0f, 1.0f, -340.0f}, {0.0f, 1.0f, -330.0f}, {85.0f, 1.0f, -340.0f}, {145.0f, 1.0f, -315.0f},
		{-125.0f, 1.0f, -280.0f}, {-45.0f, 1.0f, -285.0f}, {45.0f, 1.0f, -275.0f}, {125.0f, 1.0f, -270.0f},
		{-150.0f, 1.0f, -225.0f}, {-80.0f, 1.0f, -230.0f}, {0.0f, 1.0f, -215.0f}, {80.0f, 1.0f, -225.0f}, {150.0f, 1.0f, -205.0f},
		{-130.0f, 1.0f, -165.0f}, {-50.0f, 1.0f, -155.0f}, {50.0f, 1.0f, -160.0f}, {130.0f, 1.0f, -145.0f},
		{-115.0f, 1.0f, -95.0f}, {-35.0f, 1.0f, -105.0f}, {45.0f, 1.0f, -85.0f}, {115.0f, 1.0f, -75.0f},
		{-75.0f, 1.0f, -35.0f}, {75.0f, 1.0f, -30.0f},
	};
	constexpr float kArenaHorizontalScale = 0.83f;
	constexpr float kArenaVerticalScale = 0.6f;
	for (size_t i = 0; i < std::size(spawnPositions); ++i) {
		const Vector3& position = spawnPositions[i];
		auto* enemy = new Enemy();
		enemy->Initialize(summonedEnemyModel_, &camera_, {position.x * kArenaHorizontalScale, position.y, position.z * kArenaVerticalScale});
		const int archetype = (i % 6 == 4 || i % 6 == 5) ? 2 : ((i % 3 == 1) ? 1 : 0);
		enemy->SetTopDownChaseTarget(player_, 1.0f);
		enemy->SetTopDownArchetype(archetype);
		enemy->SetTopDownObstacles(&aramObstacleBounds_);
		enemy->SetTopDownFlowField(&aramEnemyFlowField_);
		enemy->SetGameScene(this);
		enemies_.push_back(enemy);
	}
	aramStageEnemiesRemaining_ = static_cast<int>(std::size(spawnPositions));
}

void GameScene::StartAramStageTwo() {
	if (!player_) {
		return;
	}
	aramStageNumber_ = 2;
	aramStageBannerTimer_ = 2.8f;
	aramElapsedTime_ = 0.0f;
	aramSkillPending_ = false;
	aramSkillVisualTimer_ = 0.0f;
	aramProjectiles_.clear();
	for (Enemy* enemy : enemies_) {
		delete enemy;
	}
	enemies_.clear();
	player_->SetTopDownPosition({0.0f, 1.0f, -180.0f});
	if (aramGateObstacleIndex_ >= 0) {
		auto& gate = *aramObstacles_[static_cast<size_t>(aramGateObstacleIndex_)];
		gate.worldTransform.translation_.y = 9.0f;
		UpdateWorldTransform(gate.worldTransform);
		AABB& bounds = aramObstacleBounds_[static_cast<size_t>(aramGateObstacleIndex_)];
		bounds.min.y = 0.0f;
		bounds.max.y = 18.0f;
	}
	aramGateOpen_ = false;
	aramGateOpening_ = false;
	aramGateAnimationTimer_ = 0.0f;
	aramGateCinematicState_ = AramGateCinematicState::kIdle;
	aramFlowTargetCellX_ = -1;
	aramFlowTargetCellZ_ = -1;
	if (cameraController_) {
		cameraController_->Reset();
	}
	SpawnStageTwoEnemies();
}

void GameScene::StartAramBossStage() {
	if (!player_) {
		return;
	}
	for (Enemy* enemy : enemies_) {
		delete enemy;
	}
	enemies_.clear();
	aramProjectiles_.clear();
	aramBossProjectiles_.clear();
	aramObstacles_.clear();
	aramObstacleBounds_.clear();
	aramGateObstacleIndex_ = -1;
	aramBossArenaWallsCreated_ = false;
	aramStageNumber_ = 3;
	aramStageBannerTimer_ = 3.0f;
	aramBossActive_ = true;
	aramBossVictory_ = false;
	aramBossHp_ = kAramBossMaxHp;
	aramBossPatternIndex_ = -1;
	aramBossNextPatternIndex_ = 0;
	aramBossPatternCooldown_ = 2.0f;
	aramBossTelegraphTimer_ = 0.0f;
	aramBossTackleDashTimer_ = 0.0f;
	aramBossTacklesRemaining_ = 0;
	aramBossVolleyShotsRemaining_ = 0;
	aramBossVolleyTimer_ = 0.0f;
	aramBossTransform_.Initialize();
	aramBossTransform_.scale_ = {10.0f, 10.0f, 10.0f};
	aramBossTransform_.rotation_ = {0.0f, -std::numbers::pi_v<float> / 2.0f, 0.0f};
	// カメラはプレイヤーのZ-側から+Z方向を見るため、ボスはカメラの前方に置く。
	aramBossTransform_.translation_ = {0.0f, 12.0f, 20.0f};
	aramBossColor_.Initialize();
	aramBossColor_.SetColor({0.72f, 0.72f, 1.0f, 1.0f});
	aramBossCoreTransform_.Initialize();
	aramBossCoreTransform_.scale_ = {8.5f, 8.5f, 8.5f};
	aramBossCoreColor_.Initialize();
	aramBossCoreColor_.SetColor({0.52f, 0.20f, 0.78f, 1.0f});
	aramBossRockTransform_.Initialize();
	aramBossRockTransform_.scale_ = {6.0f, 6.0f, 6.0f};
	aramBossRockColor_.Initialize();
	aramBossRockColor_.SetColor({1.0f, 1.0f, 1.0f, 1.0f});
	aramBossRockFallActive_ = false;
	aramBossRockFallTimer_ = 0.0f;
	UpdateWorldTransform(aramBossTransform_);
	player_->SetTopDownPosition({0.0f, 1.0f, 38.0f});
	aramShopOpen_ = false;
	aramGateOpen_ = false;
	aramGateOpening_ = false;
	aramGateCinematicState_ = AramGateCinematicState::kIdle;
	aramStageEnemiesRemaining_ = 0;

	// ステージ1・2より狭い、横120×奥行160程度の囲まれたボスアリーナを作る。
	if (!aramBossArenaWallsCreated_) {
		constexpr float kWallBlockSize = 10.0f;
		const auto addBossWall = [this](float x, float z) {
			auto wall = std::make_unique<AramObstacle>();
			wall->isRock = true;
			wall->worldTransform.Initialize();
			wall->worldTransform.scale_ = {5.0f, 5.0f, 5.0f};
			wall->worldTransform.translation_ = {x, 5.0f, z};
			wall->objectColor.Initialize();
			wall->objectColor.SetColor({0.67f, 0.70f, 0.76f, 1.0f});
			UpdateWorldTransform(wall->worldTransform);
			aramObstacleBounds_.push_back({{x - 5.0f, 0.0f, z - 5.0f}, {x + 5.0f, 10.0f, z + 5.0f}});
			aramObstacles_.push_back(std::move(wall));
		};
		for (int i = 0; i < 12; ++i) {
			const float x = -55.0f + static_cast<float>(i) * kWallBlockSize;
			addBossWall(x, -80.0f);
			addBossWall(x, 80.0f);
		}
		for (int i = 0; i < 15; ++i) {
			const float z = -70.0f + static_cast<float>(i) * kWallBlockSize;
			addBossWall(-60.0f, z);
			addBossWall(60.0f, z);
		}
		aramBossArenaWallsCreated_ = true;
	}
	if (cameraController_) {
		CameraController::Rect bossBounds;
		bossBounds.left = -47.0f;
		bossBounds.right = 47.0f;
		bossBounds.bottom = -62.0f;
		bossBounds.top = 62.0f;
		cameraController_->SetFollowBounds(bossBounds);
		cameraController_->Reset();
	}
}

void GameScene::CompleteAramBossPattern() {
	aramBossPatternIndex_ = -1;
	aramBossNextPatternIndex_ = (aramBossNextPatternIndex_ + 1) % 4;
	aramBossPatternCooldown_ = 1.8f;
	aramBossTelegraphTimer_ = 0.0f;
	aramBossTackleDashTimer_ = 0.0f;
	aramBossTacklesRemaining_ = 0;
	aramBossVolleyShotsRemaining_ = 0;
	aramBossVolleyTimer_ = 0.0f;
	aramBossRockFallActive_ = false;
	aramBossRockFallTimer_ = 0.0f;
}

void GameScene::DamageAramBoss(int damage, const Vector3& hitPosition) {
	if (!aramBossActive_ || damage <= 0) {
		return;
	}
	aramBossHp_ = (std::max)(0, aramBossHp_ - damage);
	const Vector3 bossPosition = aramBossTransform_.translation_;
	const AABB bossBounds{
		{bossPosition.x - 9.0f, bossPosition.y - 5.0f, bossPosition.z - 9.0f},
		{bossPosition.x + 9.0f, bossPosition.y + 8.0f, bossPosition.z + 9.0f}};
	CreateHitEffectAtContact(hitPosition, bossBounds, aramBossHp_ == 0);
	if (aramBossHp_ == 0) {
		aramBossActive_ = false;
		aramBossVictory_ = true;
		clearMenuSelection_ = 0;
		aramBossClearTimer_ = 0.0f;
		phase_ = Phase::kStageClear;
		StopGameBgm();
		PlayResultSound();
	}
}

void GameScene::SpawnAramBossVolley() {
	if (!aramProjectileModel_ || !player_) {
		return;
	}
	const Vector3 origin = aramBossTransform_.translation_;
	const Vector3 playerPosition = player_->GetWorldPosition();
	const float baseAngle = std::atan2(playerPosition.x - origin.x, playerPosition.z - origin.z);
	constexpr int kProjectileCount = 7;
	constexpr float kSpreadAngle = 0.62f;
	for (int i = 0; i < kProjectileCount; ++i) {
		const float t = static_cast<float>(i) / static_cast<float>(kProjectileCount - 1);
		const float angle = baseAngle + (t * 2.0f - 1.0f) * kSpreadAngle;
		auto projectile = std::make_unique<AramBossProjectile>();
		projectile->worldTransform.Initialize();
		projectile->worldTransform.scale_ = {1.65f, 1.65f, 1.65f};
		projectile->worldTransform.translation_ = {origin.x, 1.3f, origin.z};
		projectile->direction = {std::sin(angle), std::cos(angle)};
		projectile->objectColor.Initialize();
		projectile->objectColor.SetColor({1.0f, 0.23f, 0.07f, 1.0f});
		UpdateWorldTransform(projectile->worldTransform);
		aramBossProjectiles_.push_back(std::move(projectile));
	}
}

void GameScene::UpdateAramBoss() {
	if (!aramBossActive_ || !player_) {
		return;
	}
	constexpr float kDeltaTime = 1.0f / 60.0f;
	constexpr float kBossHalfSize = 8.0f;
	constexpr float kProjectileSpeed = 0.58f;
	const Vector3 playerPosition = player_->GetWorldPosition();
	const float faceX = playerPosition.x - aramBossTransform_.translation_.x;
	const float faceZ = playerPosition.z - aramBossTransform_.translation_.z;
	aramBossTransform_.rotation_.y = std::atan2(faceX, faceZ) - std::numbers::pi_v<float> / 2.0f;
	aramBossTransform_.translation_.y = 12.0f + std::sin(aramElapsedTime_ * 2.5f) * 0.35f;
	UpdateWorldTransform(aramBossTransform_);

	if (aramBossPatternIndex_ < 0) {
		aramBossPatternCooldown_ = (std::max)(0.0f, aramBossPatternCooldown_ - kDeltaTime);
		if (aramBossPatternCooldown_ <= 0.0f) {
			aramBossPatternIndex_ = aramBossNextPatternIndex_;
			aramBossAttackTarget_ = playerPosition;
			aramBossTelegraphTimer_ = aramBossPatternIndex_ == 3 ? 1.25f : 0.9f;
			PlayBossWarningSound();
		}
		return;
	}
	if (aramBossRockFallActive_) {
		constexpr float kRockFallDuration = 0.78f;
		aramBossRockFallTimer_ += kDeltaTime;
		const float progress = std::clamp(aramBossRockFallTimer_ / kRockFallDuration, 0.0f, 1.0f);
		const float easedProgress = progress * progress * (3.0f - 2.0f * progress);
		aramBossRockTransform_.translation_ = {
			aramBossAttackTarget_.x,
			52.0f - 47.0f * easedProgress,
			aramBossAttackTarget_.z};
		aramBossRockTransform_.rotation_.x += 2.4f * kDeltaTime;
		aramBossRockTransform_.rotation_.y += 1.8f * kDeltaTime;
		aramBossRockTransform_.rotation_.z += 1.2f * kDeltaTime;
		UpdateWorldTransform(aramBossRockTransform_);
		if (progress >= 1.0f) {
			const Vector3 currentPlayerPosition = player_->GetWorldPosition();
			const float dx = currentPlayerPosition.x - aramBossAttackTarget_.x;
			const float dz = currentPlayerPosition.z - aramBossAttackTarget_.z;
			if (dx * dx + dz * dz <= 22.0f * 22.0f && !player_->IsDodging()) {
				player_->OnCollision(boss_);
			}
			const AABB impactBounds{
				{aramBossAttackTarget_.x - 6.0f, 0.0f, aramBossAttackTarget_.z - 6.0f},
				{aramBossAttackTarget_.x + 6.0f, 12.0f, aramBossAttackTarget_.z + 6.0f}};
			CreateHitEffectAtContact(aramBossAttackTarget_, impactBounds);
			if (cameraController_) {
				cameraController_->StartShake(20, 0.28f);
			}
			aramBossRockFallActive_ = false;
			CompleteAramBossPattern();
		}
		return;
	}
	if (aramBossPatternIndex_ == 1 && aramBossVolleyShotsRemaining_ > 0) {
		aramBossVolleyTimer_ -= kDeltaTime;
		if (aramBossVolleyTimer_ <= 0.0f) {
			aramBossAttackTarget_ = player_->GetWorldPosition();
			SpawnAramBossVolley();
			--aramBossVolleyShotsRemaining_;
			aramBossVolleyTimer_ = 0.3f;
			if (aramBossVolleyShotsRemaining_ == 0) {
				CompleteAramBossPattern();
			}
		}
		return;
	}

	if (aramBossPatternIndex_ == 2 && aramBossTackleDashTimer_ > 0.0f) {
		const float dx = aramBossAttackTarget_.x - aramBossTransform_.translation_.x;
		const float dz = aramBossAttackTarget_.z - aramBossTransform_.translation_.z;
		const float distance = std::sqrt(dx * dx + dz * dz);
		if (distance > 0.001f) {
			const float step = (std::min)(kProjectileSpeed * 2.2f, distance);
			const float moveX = dx / distance * step;
			const float moveZ = dz / distance * step;
			const float oldX = aramBossTransform_.translation_.x;
			aramBossTransform_.translation_.x += moveX;
			AABB bossBounds{{aramBossTransform_.translation_.x - kBossHalfSize, 0.0f, aramBossTransform_.translation_.z - kBossHalfSize},
				{aramBossTransform_.translation_.x + kBossHalfSize, 18.0f, aramBossTransform_.translation_.z + kBossHalfSize}};
			for (const AABB& obstacle : aramObstacleBounds_) {
				if (IsCollision(bossBounds, obstacle)) { aramBossTransform_.translation_.x = oldX; break; }
			}
			const float oldZ = aramBossTransform_.translation_.z;
			aramBossTransform_.translation_.z += moveZ;
			bossBounds.min.z = aramBossTransform_.translation_.z - kBossHalfSize;
			bossBounds.max.z = aramBossTransform_.translation_.z + kBossHalfSize;
			for (const AABB& obstacle : aramObstacleBounds_) {
				if (IsCollision(bossBounds, obstacle)) { aramBossTransform_.translation_.z = oldZ; break; }
			}
		}
		aramBossTackleDashTimer_ -= kDeltaTime;
		UpdateWorldTransform(aramBossTransform_);
		const Vector3 currentPlayerPosition = player_->GetWorldPosition();
		const float hitDx = currentPlayerPosition.x - aramBossTransform_.translation_.x;
		const float hitDz = currentPlayerPosition.z - aramBossTransform_.translation_.z;
		if (hitDx * hitDx + hitDz * hitDz < 13.0f * 13.0f && !player_->IsDodging()) {
			player_->OnCollision(boss_);
		}
		if (aramBossTackleDashTimer_ <= 0.0f || distance < 2.0f) {
			--aramBossTacklesRemaining_;
			if (aramBossTacklesRemaining_ > 0) {
				aramBossAttackTarget_ = currentPlayerPosition;
				aramBossTelegraphTimer_ = 0.55f;
			} else {
				CompleteAramBossPattern();
			}
		}
		return;
	}

	if (aramBossTelegraphTimer_ > 0.0f) {
		aramBossTelegraphTimer_ -= kDeltaTime;
		if (aramBossTelegraphTimer_ > 0.0f) {
			return;
		}
		switch (aramBossPatternIndex_) {
		case 0: {
			PlayBossSummonSound();
			// 6体を横一列に召喚し、通常種と素早い種を交互に配置する。
			for (int i = 0; i < 6; ++i) {
				const float spawnX = aramBossTransform_.translation_.x + (static_cast<float>(i) - 2.5f) * 14.0f;
				auto* minion = new Enemy();
				minion->Initialize(summonedEnemyModel_, &camera_, {spawnX, 1.0f, aramBossTransform_.translation_.z + 18.0f});
				minion->SetTopDownChaseTarget(player_, 1.0f);
				minion->SetTopDownArchetype(i % 2);
				minion->SetTopDownObstacles(&aramObstacleBounds_);
				minion->SetTopDownFlowField(&aramEnemyFlowField_);
				minion->SetGameScene(this);
				enemies_.push_back(minion);
			}
			CompleteAramBossPattern();
			break;
		}
		case 1:
			SpawnAramBossVolley();
			aramBossVolleyShotsRemaining_ = 2;
			aramBossVolleyTimer_ = 0.3f;
			break;
		case 2:
			aramBossAttackTarget_ = player_->GetWorldPosition();
			if (aramBossTacklesRemaining_ <= 0) { aramBossTacklesRemaining_ = 3; }
			aramBossTackleDashTimer_ = 0.42f;
			cameraController_->StartShake(8, 0.1f);
			break;
		case 3: {
			// 予告サークルの真上から岩を落とし、着地時に範囲ダメージ。
			aramBossRockFallActive_ = true;
			aramBossRockFallTimer_ = 0.0f;
			aramBossRockTransform_.rotation_ = {};
			aramBossRockTransform_.translation_ = {aramBossAttackTarget_.x, 52.0f, aramBossAttackTarget_.z};
			UpdateWorldTransform(aramBossRockTransform_);
			break;
		}
		}
		return;
	}
	if (aramBossPatternIndex_ == 2 && aramBossTacklesRemaining_ > 0) {
		aramBossAttackTarget_ = player_->GetWorldPosition();
		aramBossTelegraphTimer_ = 0.55f;
		PlayBossWarningSound();
	}
}

void GameScene::UpdateAramBossProjectiles() {
	constexpr float kDeltaTime = 1.0f / 60.0f;
	constexpr float kSpeed = 0.58f;
	for (auto it = aramBossProjectiles_.begin(); it != aramBossProjectiles_.end();) {
		AramBossProjectile& projectile = **it;
		projectile.age += kDeltaTime;
		projectile.worldTransform.translation_.x += projectile.direction.x * kSpeed;
		projectile.worldTransform.translation_.z += projectile.direction.y * kSpeed;
		UpdateWorldTransform(projectile.worldTransform);
		const Vector3 position = projectile.worldTransform.translation_;
		const AABB shotBounds{{position.x - 1.5f, 0.0f, position.z - 1.5f}, {position.x + 1.5f, 3.0f, position.z + 1.5f}};
		bool remove = projectile.age >= 8.0f;
		if (!remove && player_ && !player_->IsDodging() && IsCollision(shotBounds, player_->GetAABB())) {
			player_->OnCollision(boss_);
			remove = true;
		}
		if (!remove) {
			for (const AABB& obstacle : aramObstacleBounds_) {
				if (IsCollision(shotBounds, obstacle)) { remove = true; break; }
			}
		}
		if (remove) { it = aramBossProjectiles_.erase(it); } else { ++it; }
	}
}

void GameScene::CreateAramObstacles() {
	if (!aramCubeModel_ || !aramRockModel_) {
		return;
	}
	struct Placement {
		float x;
		float z;
		float width;
		float height;
		float depth;
		Vector4 color;
		float baseY = 0.0f;
		bool isGate = false;
		bool isRock = true;
	};
	// ステージ1の岩場。中央から門までの進路を塞がないように配置する。
	const Placement placements[] = {
		{-145.0f, -305.0f, 18.0f, 7.0f, 16.0f, {0.58f, 0.55f, 0.48f, 1.0f}},
		{-70.0f, -278.0f, 11.0f, 5.0f, 13.0f, {0.48f, 0.52f, 0.57f, 1.0f}},
		{65.0f, -320.0f, 15.0f, 8.0f, 12.0f, {0.57f, 0.48f, 0.40f, 1.0f}},
		{145.0f, -250.0f, 19.0f, 6.0f, 17.0f, {0.50f, 0.54f, 0.58f, 1.0f}},
		{-135.0f, -190.0f, 13.0f, 9.0f, 12.0f, {0.54f, 0.49f, 0.42f, 1.0f}},
		{-45.0f, -210.0f, 17.0f, 5.0f, 10.0f, {0.52f, 0.56f, 0.49f, 1.0f}},
		{85.0f, -165.0f, 12.0f, 7.0f, 16.0f, {0.48f, 0.52f, 0.58f, 1.0f}},
		{150.0f, -115.0f, 16.0f, 10.0f, 13.0f, {0.57f, 0.48f, 0.40f, 1.0f}},
		{-155.0f, -45.0f, 14.0f, 6.0f, 18.0f, {0.51f, 0.55f, 0.48f, 1.0f}},
		{135.0f, -35.0f, 20.0f, 8.0f, 12.0f, {0.56f, 0.51f, 0.44f, 1.0f}},
		{-115.0f, 45.0f, 18.0f, 8.0f, 14.0f, {0.49f, 0.53f, 0.58f, 1.0f}},
		{105.0f, 45.0f, 13.0f, 5.0f, 16.0f, {0.53f, 0.57f, 0.49f, 1.0f}},
		// 左側に置く小さな屋台。カウンターは1つだけにする。
		{0.0f, 265.0f, 68.0f, 10.0f, 14.0f, {0.42f, 0.25f, 0.14f, 1.0f}, 0.0f, false, false},
		{0.0f, 315.0f, 72.0f, 16.0f, 8.0f, {0.36f, 0.23f, 0.15f, 1.0f}, 0.0f, false, false},
		{0.0f, 289.0f, 82.0f, 5.0f, 48.0f, {0.68f, 0.24f, 0.15f, 1.0f}, 19.0f, false, false},
		{-36.0f, 289.0f, 7.0f, 20.0f, 7.0f, {0.42f, 0.28f, 0.17f, 1.0f}, 0.0f, false, false},
		{36.0f, 289.0f, 7.0f, 20.0f, 7.0f, {0.42f, 0.28f, 0.17f, 1.0f}, 0.0f, false, false},
		// 店主の帽子。高い位置なのでプレイヤーの通行を妨げない。
		{0.0f, 287.0f, 12.0f, 1.2f, 12.0f, {0.25f, 0.16f, 0.09f, 1.0f}, 3.1f, false, false},
		{0.0f, 287.0f, 7.0f, 3.5f, 7.0f, {0.25f, 0.16f, 0.09f, 1.0f}, 4.1f, false, false},
		// 門板。全スライム撃破後に持ち上がる。
		{0.0f, 105.0f, 48.0f, 18.0f, 4.0f, {0.30f, 0.22f, 0.15f, 1.0f}, 0.0f, true, false},
	};
	constexpr float kArenaHorizontalScale = 0.83f;
	constexpr float kArenaVerticalScale = 0.6f;
	aramObstacles_.reserve(std::size(placements) + 192);
	aramObstacleBounds_.reserve(std::size(placements) + 192);
	for (const Placement& placement : placements) {
		auto obstacle = std::make_unique<AramObstacle>();
		obstacle->isRock = placement.isRock;
		obstacle->worldTransform.Initialize();
		const float scaledX = placement.x * kArenaHorizontalScale;
		const float scaledZ = placement.z * kArenaVerticalScale;
		const float scaledWidth = placement.width * kArenaHorizontalScale;
		const float scaledDepth = placement.depth * kArenaVerticalScale;
		obstacle->worldTransform.scale_ = {scaledWidth * 0.5f, placement.height * 0.5f, scaledDepth * 0.5f};
		obstacle->worldTransform.translation_ = {scaledX, placement.baseY + placement.height * 0.5f, scaledZ};
		obstacle->objectColor.Initialize();
		obstacle->objectColor.SetColor(placement.isRock ? Vector4{1.0f, 1.0f, 1.0f, 1.0f} : placement.color);
		UpdateWorldTransform(obstacle->worldTransform);
		aramObstacleBounds_.push_back({
			{scaledX - scaledWidth * 0.5f, placement.baseY, scaledZ - scaledDepth * 0.5f},
			{scaledX + scaledWidth * 0.5f, placement.baseY + placement.height, scaledZ + scaledDepth * 0.5f}});
		if (placement.isGate) {
			aramGateObstacleIndex_ = static_cast<int>(aramObstacles_.size());
		}
		aramObstacles_.push_back(std::move(obstacle));
	}

	// 門の周囲も、引き延ばしたモデルを使わず正方形の石ブロックで組む。
	constexpr float kGateBlockSize = 10.0f;
	constexpr float kGateBlockHalf = kGateBlockSize * 0.5f;
	const auto addGateBlock = [this, kGateBlockHalf, kGateBlockSize](float x, float y, float z) {
		auto block = std::make_unique<AramObstacle>();
		block->isRock = true;
		block->worldTransform.Initialize();
		block->worldTransform.scale_ = {kGateBlockHalf, kGateBlockHalf, kGateBlockHalf};
		block->worldTransform.translation_ = {x, y + kGateBlockHalf, z};
		block->objectColor.Initialize();
		block->objectColor.SetColor({0.68f, 0.70f, 0.74f, 1.0f});
		UpdateWorldTransform(block->worldTransform);
		aramObstacleBounds_.push_back({
			{x - kGateBlockHalf, y, z - kGateBlockHalf},
			{x + kGateBlockHalf, y + kGateBlockSize, z + kGateBlockHalf}});
		aramObstacles_.push_back(std::move(block));
	};
	constexpr float kGateZ = 63.0f;
	// 門の左右に続く一段の壁。中央部分は開閉する門板のため空けておく。
	for (int i = 0; i < 12; ++i) {
		const float x = -145.0f + static_cast<float>(i) * kGateBlockSize;
		addGateBlock(x, 0.0f, kGateZ);
		addGateBlock(-x, 0.0f, kGateZ);
	}
	// 門柱は二段積み、上部の梁もブロックを横に並べて作る。
	for (float x : {-25.0f, 25.0f}) {
		addGateBlock(x, 0.0f, kGateZ);
		addGateBlock(x, kGateBlockSize, kGateZ);
	}
	for (int i = 0; i < 6; ++i) {
		addGateBlock(-25.0f + static_cast<float>(i) * kGateBlockSize, 21.0f, kGateZ);
	}
	// 門の先へ続く通路の左右壁も、同じブロックで並べる。
	for (int i = 0; i < 5; ++i) {
		const float z = 71.0f + static_cast<float>(i) * kGateBlockSize;
		addGateBlock(-33.2f, 0.0f, z);
		addGateBlock(33.2f, 0.0f, z);
	}

	// 正方形の石ブロックを並べ、床の端を視覚的に分かる壁にする。
	constexpr float kArenaHalfWidth = 150.0f;
	constexpr float kArenaHalfDepth = 220.0f;
	constexpr float kBoundaryBlockSize = 10.0f;
	constexpr float kBoundaryBlockHalf = kBoundaryBlockSize * 0.5f;
	const auto addBoundaryBlock = [this, kBoundaryBlockHalf, kBoundaryBlockSize](float x, float z) {
		auto wall = std::make_unique<AramObstacle>();
		wall->isRock = true;
		wall->worldTransform.Initialize();
		wall->worldTransform.scale_ = {kBoundaryBlockHalf, kBoundaryBlockHalf, kBoundaryBlockHalf};
		wall->worldTransform.translation_ = {x, kBoundaryBlockHalf, z};
		wall->objectColor.Initialize();
		wall->objectColor.SetColor({0.78f, 0.80f, 0.84f, 1.0f});
		UpdateWorldTransform(wall->worldTransform);
		aramObstacleBounds_.push_back({
			{x - kBoundaryBlockHalf, 0.0f, z - kBoundaryBlockHalf},
			{x + kBoundaryBlockHalf, kBoundaryBlockSize, z + kBoundaryBlockHalf}});
		aramObstacles_.push_back(std::move(wall));
	};
	for (int z = 0; z < 44; ++z) {
		const float worldZ = -kArenaHalfDepth + kBoundaryBlockHalf + static_cast<float>(z) * kBoundaryBlockSize;
		addBoundaryBlock(-kArenaHalfWidth - kBoundaryBlockHalf, worldZ);
		addBoundaryBlock(kArenaHalfWidth + kBoundaryBlockHalf, worldZ);
	}
	for (int x = 0; x < 30; ++x) {
		const float worldX = -kArenaHalfWidth + kBoundaryBlockHalf + static_cast<float>(x) * kBoundaryBlockSize;
		addBoundaryBlock(worldX, -kArenaHalfDepth - kBoundaryBlockHalf);
		addBoundaryBlock(worldX, kArenaHalfDepth + kBoundaryBlockHalf);
	}
}

void GameScene::StartAramGateCinematic() {
	if (aramGateCinematicState_ != AramGateCinematicState::kIdle ||
		aramGateObstacleIndex_ < 0 || !player_ || !cameraController_) {
		return;
	}

	const auto& gate = aramObstacles_[static_cast<size_t>(aramGateObstacleIndex_)];
	const Vector3 playerPosition = player_->GetWorldPosition();
	const Vector3 cameraOffset = camera_.translation_ - playerPosition;
	aramGateCameraStart_ = camera_.translation_;
	aramGateReturnCameraPosition_ = camera_.translation_;
	aramGateCameraTarget_ = gate->worldTransform.translation_ + cameraOffset;
	// 門を画面中央より少し左に見せるため、カメラの注視位置を左へ寄せる。
	constexpr float kGateCameraLeftOffset = 6.0f;
	aramGateCameraTarget_.x -= kGateCameraLeftOffset;
	aramGateCameraTimer_ = 0.0f;
	aramGateCinematicState_ = AramGateCinematicState::kMovingToGate;
	player_->SetControlsLocked(true);
}

void GameScene::UpdateAramFlowField() {
	if (!player_) {
		return;
	}

	constexpr int kGridWidth = 40;
	constexpr int kGridHeight = 56;
	constexpr float kCellSize = 8.0f;
	constexpr float kGridOriginX = -160.0f;
	constexpr float kGridOriginZ = -224.0f;
	constexpr float kEnemyRadius = 2.0f;
	constexpr float kGroundY = 1.0f;
	const size_t cellCount = static_cast<size_t>(kGridWidth * kGridHeight);
	if (aramEnemyFlowField_.directions.size() != cellCount) {
		aramEnemyFlowField_.width = kGridWidth;
		aramEnemyFlowField_.height = kGridHeight;
		aramEnemyFlowField_.originX = kGridOriginX;
		aramEnemyFlowField_.originZ = kGridOriginZ;
		aramEnemyFlowField_.cellSize = kCellSize;
		aramEnemyFlowField_.directions.assign(cellCount, Vector2{});
	}

	const Vector3 playerPosition = player_->GetWorldPosition();
	const int targetCellX = std::clamp(static_cast<int>(std::floor((playerPosition.x - kGridOriginX) / kCellSize)), 0, kGridWidth - 1);
	const int targetCellZ = std::clamp(static_cast<int>(std::floor((playerPosition.z - kGridOriginZ) / kCellSize)), 0, kGridHeight - 1);
	if (targetCellX == aramFlowTargetCellX_ && targetCellZ == aramFlowTargetCellZ_) {
		return;
	}
	aramFlowTargetCellX_ = targetCellX;
	aramFlowTargetCellZ_ = targetCellZ;

	std::vector<uint8_t> blocked(cellCount, 0);
	for (int z = 0; z < kGridHeight; ++z) {
		for (int x = 0; x < kGridWidth; ++x) {
			const float worldX = kGridOriginX + (static_cast<float>(x) + 0.5f) * kCellSize;
			const float worldZ = kGridOriginZ + (static_cast<float>(z) + 0.5f) * kCellSize;
			const size_t index = static_cast<size_t>(z * kGridWidth + x);
			if (worldX < -150.0f + kEnemyRadius || worldX > 150.0f - kEnemyRadius ||
				worldZ < -220.0f + kEnemyRadius || worldZ > 220.0f - kEnemyRadius) {
				blocked[index] = 1;
				continue;
			}
			for (const AABB& obstacle : aramObstacleBounds_) {
				if (obstacle.max.y < kGroundY || obstacle.min.y > kGroundY + 4.0f) {
					continue;
				}
				if (worldX >= obstacle.min.x - kEnemyRadius && worldX <= obstacle.max.x + kEnemyRadius &&
					worldZ >= obstacle.min.z - kEnemyRadius && worldZ <= obstacle.max.z + kEnemyRadius) {
					blocked[index] = 1;
					break;
				}
			}
		}
	}

	int startX = targetCellX;
	int startZ = targetCellZ;
	if (blocked[static_cast<size_t>(startZ * kGridWidth + startX)]) {
		bool foundOpenCell = false;
		for (int radius = 1; radius <= 4 && !foundOpenCell; ++radius) {
			for (int dz = -radius; dz <= radius && !foundOpenCell; ++dz) {
				for (int dx = -radius; dx <= radius; ++dx) {
					const int x = startX + dx;
					const int z = startZ + dz;
					if (x >= 0 && x < kGridWidth && z >= 0 && z < kGridHeight &&
						!blocked[static_cast<size_t>(z * kGridWidth + x)]) {
						startX = x;
						startZ = z;
						foundOpenCell = true;
						break;
					}
				}
			}
		}
	}

	constexpr int kInfinity = (std::numeric_limits<int>::max)();
	std::vector<int> distance(cellCount, kInfinity);
	using QueueEntry = std::pair<int, int>;
	std::priority_queue<QueueEntry, std::vector<QueueEntry>, std::greater<QueueEntry>> open;
	const int startIndex = startZ * kGridWidth + startX;
	if (!blocked[static_cast<size_t>(startIndex)]) {
		distance[static_cast<size_t>(startIndex)] = 0;
		open.push({0, startIndex});
	}

	constexpr int kNeighborX[8] = {-1, 1, 0, 0, -1, 1, -1, 1};
	constexpr int kNeighborZ[8] = {0, 0, -1, 1, -1, -1, 1, 1};
	constexpr int kMoveCost[8] = {10, 10, 10, 10, 14, 14, 14, 14};
	while (!open.empty()) {
		const auto [currentDistance, currentIndex] = open.top();
		open.pop();
		if (currentDistance != distance[static_cast<size_t>(currentIndex)]) {
			continue;
		}
		const int currentX = currentIndex % kGridWidth;
		const int currentZ = currentIndex / kGridWidth;
		for (int direction = 0; direction < 8; ++direction) {
			const int nextX = currentX + kNeighborX[direction];
			const int nextZ = currentZ + kNeighborZ[direction];
			if (nextX < 0 || nextX >= kGridWidth || nextZ < 0 || nextZ >= kGridHeight) {
				continue;
			}
			const size_t nextIndex = static_cast<size_t>(nextZ * kGridWidth + nextX);
			if (blocked[nextIndex]) {
				continue;
			}
			if (direction >= 4) {
				const size_t sideX = static_cast<size_t>(currentZ * kGridWidth + nextX);
				const size_t sideZ = static_cast<size_t>(nextZ * kGridWidth + currentX);
				if (blocked[sideX] || blocked[sideZ]) {
					continue;
				}
			}
			const int candidateDistance = currentDistance + kMoveCost[direction];
			if (candidateDistance < distance[nextIndex]) {
				distance[nextIndex] = candidateDistance;
				open.push({candidateDistance, static_cast<int>(nextIndex)});
			}
		}
	}

	std::fill(aramEnemyFlowField_.directions.begin(), aramEnemyFlowField_.directions.end(), Vector2{});
	for (int z = 0; z < kGridHeight; ++z) {
		for (int x = 0; x < kGridWidth; ++x) {
			const int currentIndex = z * kGridWidth + x;
			const int currentDistance = distance[static_cast<size_t>(currentIndex)];
			if (blocked[static_cast<size_t>(currentIndex)] || currentDistance == kInfinity || currentDistance == 0) {
				continue;
			}
			float directionX = 0.0f;
			float directionZ = 0.0f;
			for (int direction = 0; direction < 8; ++direction) {
				const int nextX = x + kNeighborX[direction];
				const int nextZ = z + kNeighborZ[direction];
				if (nextX < 0 || nextX >= kGridWidth || nextZ < 0 || nextZ >= kGridHeight) {
					continue;
				}
				const size_t nextIndex = static_cast<size_t>(nextZ * kGridWidth + nextX);
				if (distance[nextIndex] >= currentDistance || blocked[nextIndex]) {
					continue;
				}
				if (direction >= 4) {
					const size_t sideX = static_cast<size_t>(z * kGridWidth + nextX);
					const size_t sideZ = static_cast<size_t>(nextZ * kGridWidth + x);
					if (blocked[sideX] || blocked[sideZ]) {
						continue;
					}
				}
				const float stepLength = direction >= 4 ? 1.41421356f : 1.0f;
				const float weight = static_cast<float>(currentDistance - distance[nextIndex]) / static_cast<float>(kMoveCost[direction]);
				directionX += static_cast<float>(kNeighborX[direction]) / stepLength * weight;
				directionZ += static_cast<float>(kNeighborZ[direction]) / stepLength * weight;
			}
			const float magnitude = std::sqrt(directionX * directionX + directionZ * directionZ);
			if (magnitude > 0.001f) {
				aramEnemyFlowField_.directions[static_cast<size_t>(currentIndex)] = {directionX / magnitude, directionZ / magnitude};
			}
		}
	}
}

void GameScene::UpdateAramGateCamera() {
	constexpr float kCameraMoveDuration = 1.0f;
	const float deltaTime = 1.0f / 60.0f;

	if (aramGateCinematicState_ == AramGateCinematicState::kOpening) {
		camera_.UpdateMatrix();
		return;
	}

	aramGateCameraTimer_ = (std::min)(aramGateCameraTimer_ + deltaTime, kCameraMoveDuration);
	const float t = aramGateCameraTimer_ / kCameraMoveDuration;
	const float easedT = t * t * (3.0f - 2.0f * t);
	const Vector3& cameraTarget =
		aramGateCinematicState_ == AramGateCinematicState::kMovingToGate
		? aramGateCameraTarget_
		: aramGateReturnCameraPosition_;
	camera_.translation_ = {
		aramGateCameraStart_.x + (cameraTarget.x - aramGateCameraStart_.x) * easedT,
		aramGateCameraStart_.y + (cameraTarget.y - aramGateCameraStart_.y) * easedT,
		aramGateCameraStart_.z + (cameraTarget.z - aramGateCameraStart_.z) * easedT};
	camera_.UpdateMatrix();

	if (aramGateCameraTimer_ >= kCameraMoveDuration) {
		camera_.translation_ = cameraTarget;
		camera_.UpdateMatrix();
		if (aramGateCinematicState_ == AramGateCinematicState::kMovingToGate) {
			aramGateCinematicState_ = AramGateCinematicState::kOpening;
			PlayGateOpenSound();
			aramGateOpening_ = true;
			aramGateAnimationTimer_ = 0.0f;
		} else if (aramGateCinematicState_ == AramGateCinematicState::kReturningToPlayer) {
			aramGateCinematicState_ = AramGateCinematicState::kIdle;
		}
		aramGateCameraTimer_ = 0.0f;
	}
}
void GameScene::UpdateAramGate() {
	if (!aramGateOpening_ || aramGateOpen_ || aramGateObstacleIndex_ < 0) {
		return;
	}
	constexpr float kOpenDuration = 2.0f;
	constexpr float kGateClosedY = 9.0f;
	constexpr float kGateLiftDistance = 27.0f;
	aramGateAnimationTimer_ = (std::min)(aramGateAnimationTimer_ + 1.0f / 60.0f, kOpenDuration);
	const float t = aramGateAnimationTimer_ / kOpenDuration;
	const float easedT = t * t * (3.0f - 2.0f * t);
	auto& gate = *aramObstacles_[static_cast<size_t>(aramGateObstacleIndex_)];
	gate.worldTransform.translation_.y = kGateClosedY + kGateLiftDistance * easedT;
	UpdateWorldTransform(gate.worldTransform);
	AABB& gateBounds = aramObstacleBounds_[static_cast<size_t>(aramGateObstacleIndex_)];
	gateBounds.min.y = gate.worldTransform.translation_.y - 9.0f;
	gateBounds.max.y = gate.worldTransform.translation_.y + 9.0f;
	if (aramGateAnimationTimer_ >= kOpenDuration) {
		StopGateOpenSound();
		aramGateOpening_ = false;
		aramGateOpen_ = true;
		aramGateCinematicState_ = AramGateCinematicState::kReturningToPlayer;
		aramGateCameraStart_ = camera_.translation_;
		aramGateCameraTimer_ = 0.0f;
	}
}

void GameScene::CreateAramShopFloor() {
	if (!aramLaneModel_) {
		return;
	}
	constexpr int kTilesX = 10;
	constexpr int kTilesZ = 8;
	constexpr float kTileLength = 10.0f;
	constexpr float kShopCenterX = 0.0f;
		constexpr float kShopCenterZ = 180.0f;
	aramShopFloorTiles_.reserve(kTilesX * kTilesZ);
	for (int z = 0; z < kTilesZ; ++z) {
		for (int x = 0; x < kTilesX; ++x) {
			auto tile = std::make_unique<AramShopFloorTile>();
			tile->worldTransform.Initialize();
			tile->worldTransform.scale_ = {kTileLength, 1.0f, kTileLength};
			tile->worldTransform.translation_ = {
				kShopCenterX + (static_cast<float>(x) - (kTilesX - 1) * 0.5f) * kTileLength,
				0.02f,
				kShopCenterZ + (static_cast<float>(z) - (kTilesZ - 1) * 0.5f) * kTileLength};
			tile->objectColor.Initialize();
			tile->objectColor.SetColor({0.58f, 0.62f, 0.66f, 1.0f});
			UpdateWorldTransform(tile->worldTransform);
			aramShopFloorTiles_.push_back(std::move(tile));
		}
	}
}

void GameScene::SpawnAramXpOrb(const Vector3& position) {
	if (!aramCoinModel_) {
		return;
	}
	auto orb = std::make_unique<AramXpOrb>();
	orb->worldTransform.Initialize();
	orb->worldTransform.scale_ = {1.0f, 1.0f, 1.0f};
	orb->worldTransform.translation_ = {position.x, 0.65f, position.z};
	orb->objectColor.Initialize();
	orb->objectColor.SetColor({1.0f, 1.0f, 1.0f, 1.0f});
	UpdateWorldTransform(orb->worldTransform);
	aramXpOrbs_.push_back(std::move(orb));
}

void GameScene::CheckAramSoloCollisions() {
	if (!player_) {
		return;
	}
	const AABB playerBounds = player_->GetAABB();
	for (Enemy* enemy : enemies_) {
		if (enemy->IsCollisionDisabled()) {
			continue;
		}
		const AABB enemyBounds = enemy->GetAABB();
		if (!player_->IsDodging() && IsCollision(playerBounds, enemyBounds)) {
			player_->OnCollision(enemy);
		}
	}

}

void GameScene::UpdateAramPlayerAim() {
	if (!player_) {
		return;
	}

	const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	if (screenWidth <= 0.0f || screenHeight <= 0.0f) {
		return;
	}

	const Vector2 mouse = Input::GetInstance()->GetMousePosition();
	const float ndcX = 2.0f * mouse.x / screenWidth - 1.0f;
	const float ndcY = 1.0f - 2.0f * mouse.y / screenHeight;
	const float tanHalfFovY = std::tan(camera_.fovAngleY * 0.5f);
	const float pitchSin = std::sin(camera_.rotation_.x);
	const float pitchCos = std::cos(camera_.rotation_.x);
	const Vector3 rayDirection{
		ndcX * tanHalfFovY * camera_.aspectRatio,
		ndcY * tanHalfFovY * pitchCos - pitchSin,
		ndcY * tanHalfFovY * pitchSin + pitchCos};
	if (rayDirection.y >= -0.001f) {
		return;
	}

	const float rayDistance = -camera_.translation_.y / rayDirection.y;
	const float targetX = camera_.translation_.x + rayDirection.x * rayDistance;
	const float targetZ = camera_.translation_.z + rayDirection.z * rayDistance;
	player_->SetTopDownAimTarget(targetX, targetZ);
}

bool GameScene::GetAramMouseGroundTarget(Vector3& target) const {
	const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	if (screenWidth <= 0.0f || screenHeight <= 0.0f) {
		return false;
	}
	const Vector2 mouse = Input::GetInstance()->GetMousePosition();
	const float ndcX = 2.0f * mouse.x / screenWidth - 1.0f;
	const float ndcY = 1.0f - 2.0f * mouse.y / screenHeight;
	const float tanHalfFovY = std::tan(camera_.fovAngleY * 0.5f);
	const float pitchSin = std::sin(camera_.rotation_.x);
	const float pitchCos = std::cos(camera_.rotation_.x);
	const Vector3 rayDirection{
		ndcX * tanHalfFovY * camera_.aspectRatio,
		ndcY * tanHalfFovY * pitchCos - pitchSin,
		ndcY * tanHalfFovY * pitchSin + pitchCos};
	if (rayDirection.y >= -0.001f) {
		return false;
	}
	const float rayDistance = -camera_.translation_.y / rayDirection.y;
	target = {camera_.translation_.x + rayDirection.x * rayDistance, 0.0f,
		camera_.translation_.z + rayDirection.z * rayDistance};
	target.x = (std::clamp)(target.x, -178.0f, 178.0f);
	target.z = (std::clamp)(target.z, -358.0f, 358.0f);
	return true;
}

void GameScene::UseAramSkill(int skillIndex) {
	if (!player_ || skillIndex < 0 || skillIndex > 2 || aramSkillCooldowns_[skillIndex] > 0.0f) {
		return;
	}
	if (skillIndex == 0) {
		player_->ActivateTopDownShield(90 + aramSkillUpgradeLevels_[0] * 30);
		aramSkillCooldowns_[0] = 18.0f * (1.0f - 0.1f * aramCooldownReductionLevel_);
		return;
	}
	if (aramSkillPending_ || player_->IsTopDownSkillAnimating()) {
		return;
	}

	Vector3 target{};
	if (!GetAramMouseGroundTarget(target)) {
		return;
	}
	const float radius = skillIndex == 1
		? 15.0f + static_cast<float>(aramSkillUpgradeLevels_[1]) * 4.0f
		: 30.0f + static_cast<float>(aramSkillUpgradeLevels_[2]) * 8.0f;
	if (skillIndex == 1) {
		aramSkillCooldowns_[1] = 8.0f * (1.0f - 0.1f * aramCooldownReductionLevel_);
	} else {
		aramSkillCooldowns_[2] = 30.0f * (1.0f - 0.1f * aramCooldownReductionLevel_);
	}
	player_->StartTopDownSkillAnimation(skillIndex, target);
	// EとRは別々の溜め時間を持ち、ハンマーが着地した時点で範囲攻撃を行う。
	const int animationFrames = skillIndex == 2 ? 132 : 96;
	aramSkillPendingDuration_ = static_cast<float>(animationFrames) * 0.75f / 60.0f;
	aramSkillPendingTimer_ = aramSkillPendingDuration_;
	aramSkillPending_ = true;
	aramSkillPendingTarget_ = target;
	aramSkillPendingRadius_ = radius;
	// 溜め中に着弾予定の範囲を表示しておく。
	aramSkillVisualPosition_ = target;
	aramSkillVisualRadius_ = radius;
	aramSkillVisualTimer_ = 0.0f;
	aramSkillVisualIndex_ = skillIndex;
	PlayUiConfirmSound();
}

void GameScene::ResolveAramAreaSkill(int skillIndex, const Vector3& target, float radius) {
	if (!player_ || (skillIndex != 1 && skillIndex != 2)) {
		return;
	}
	bool hitEnemy = false;
	for (Enemy* enemy : enemies_) {
		if (enemy->IsDying() || enemy->IsCollisionDisabled()) {
			continue;
		}
		const Vector3 enemyPosition = enemy->GetWorldPosition();
		const float dx = enemyPosition.x - target.x;
		const float dz = enemyPosition.z - target.z;
		if (dx * dx + dz * dz <= radius * radius) {
			const AABB enemyBounds = enemy->GetAABB();
			const bool killed = enemy->OnProjectileHit(skillIndex == 1 ? 12 : 24);
			hitEnemy = true;
			CreateHitEffectAtContact(target, enemyBounds);
			if (killed) {
				SpawnAramXpOrb(enemyPosition);
				if (aramStageEnemiesRemaining_ > 0) {
					--aramStageEnemiesRemaining_;
					if (aramStageEnemiesRemaining_ == 0) {
						StartAramGateCinematic();
						aramGateAnimationTimer_ = 0.0f;
					}
				}
			}
		}
	}
	if (aramBossActive_) {
		const Vector3 bossPosition = aramBossTransform_.translation_;
		const float dx = bossPosition.x - target.x;
		const float dz = bossPosition.z - target.z;
		if (dx * dx + dz * dz <= (radius + 9.0f) * (radius + 9.0f)) {
			DamageAramBoss(skillIndex == 1 ? 12 : 24, target);
			hitEnemy = true;
		}
	}
	if (hitEnemy) {
		if (skillIndex == 1) {
			PlayESkillSound();
		} else {
			PlayRSkillSound();
		}
	}
}

bool GameScene::IsPlayerNearAramShop() const {
	if (!player_) {
		return false;
	}
	const Vector3 position = player_->GetWorldPosition();
	const float dx = position.x - aramShopkeeperTransform_.translation_.x;
	const float dz = position.z - aramShopkeeperTransform_.translation_.z;
	return dx * dx + dz * dz <= 24.0f * 24.0f;
}

void GameScene::UpdateAramShop() {
	if (Input::GetInstance()->TriggerKey(DIK_ESCAPE)) {
		aramShopOpen_ = false;
		aramShopCheckpointAvailable_ = true;
		aramCheckpointStageNumber_ = aramStageNumber_;
		if (aramStageNumber_ == 1) {
			StartAramStageTwo();
		} else if (aramStageNumber_ == 2) {
			StartAramBossStage();
		}
		return;
	}
	const float width = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float height = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	constexpr int kColumns = 3;
	const float cardWidth = width * 0.235f;
	const float cardHeight = height * 0.245f;
	const float cardGapX = width * 0.035f;
	const float cardGapY = height * 0.025f;
	const float startX = (width - (cardWidth * kColumns + cardGapX * (kColumns - 1))) * 0.5f;
	const float firstY = height * 0.235f;
	const Vector2 mouse = Input::GetInstance()->GetMousePosition();
	bool mouseOnCard = false;
	for (int i = 0; i < 6; ++i) {
		const float x = startX + (i % kColumns) * (cardWidth + cardGapX);
		const float y = firstY + (i / kColumns) * (cardHeight + cardGapY);
		if (mouse.x >= x && mouse.x <= x + cardWidth && mouse.y >= y && mouse.y <= y + cardHeight) {
			if (aramShopSelection_ != i) { PlayUiCursorMoveSound(); }
			aramShopSelection_ = i;
			mouseOnCard = true;
		}
	}
	if (Input::GetInstance()->TriggerKey(DIK_A) || Input::GetInstance()->TriggerKey(DIK_LEFT)) {
		aramShopSelection_ = (aramShopSelection_ / kColumns) * kColumns + (aramShopSelection_ % kColumns + kColumns - 1) % kColumns;
		PlayUiCursorMoveSound();
	} else if (Input::GetInstance()->TriggerKey(DIK_D) || Input::GetInstance()->TriggerKey(DIK_RIGHT)) {
		aramShopSelection_ = (aramShopSelection_ / kColumns) * kColumns + (aramShopSelection_ % kColumns + 1) % kColumns;
		PlayUiCursorMoveSound();
	} else if (Input::GetInstance()->TriggerKey(DIK_W) || Input::GetInstance()->TriggerKey(DIK_UP)) {
		aramShopSelection_ = (aramShopSelection_ + 3) % 6;
		PlayUiCursorMoveSound();
	} else if (Input::GetInstance()->TriggerKey(DIK_S) || Input::GetInstance()->TriggerKey(DIK_DOWN)) {
		aramShopSelection_ = (aramShopSelection_ + 3) % 6;
		PlayUiCursorMoveSound();
	}
	const bool buyPressed = Input::GetInstance()->TriggerKey(DIK_SPACE) || Input::GetInstance()->TriggerKey(DIK_RETURN) || (mouseOnCard && Input::GetInstance()->IsTriggerMouse(0));
	if (!buyPressed) {
		return;
	}
	constexpr int costs[6] = {20, 35, 60, 40, 50, 15};
	const bool maxed[6] = {
		aramSkillUpgradeLevels_[0] >= 3,
		aramSkillUpgradeLevels_[1] >= 3,
		aramSkillUpgradeLevels_[2] >= 3,
		aramMoveSpeedUpgradeLevel_ >= 5,
		aramCooldownReductionLevel_ >= 5,
		player_ && player_->GetHP() >= player_->GetCurrentMaxHP()};
	if (maxed[aramShopSelection_] || aramGold_ < costs[aramShopSelection_]) {
		PlayUiCursorMoveSound();
		return;
	}
	aramGold_ -= costs[aramShopSelection_];
	if (aramShopSelection_ < 3) {
		++aramSkillUpgradeLevels_[aramShopSelection_];
	} else if (aramShopSelection_ == 3) {
		++aramMoveSpeedUpgradeLevel_;
		player_->SetTopDownMoveSpeedMultiplier(1.0f + aramMoveSpeedUpgradeLevel_ * 0.10f);
	} else if (aramShopSelection_ == 4) {
		++aramCooldownReductionLevel_;
	} else if (aramShopSelection_ == 5) {
		player_->RestoreOneHP();
	}
	PlayItemPurchaseSound();
}

void GameScene::TryFireAramProjectile() {
	constexpr float kNormalAttackInterval = 1.0f / 4.0f;
	if (!player_ || !aramProjectileModel_ || aramSkillPending_ || player_->IsTopDownSkillAnimating() ||
		aramNormalAttackCooldown_ > 0.0f ||
		!Input::GetInstance()->IsPressMouse(0)) {
		return;
	}

	const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	if (screenWidth <= 0.0f || screenHeight <= 0.0f) {
		return;
	}

	const Vector2 mouse = Input::GetInstance()->GetMousePosition();
	const float ndcX = 2.0f * mouse.x / screenWidth - 1.0f;
	const float ndcY = 1.0f - 2.0f * mouse.y / screenHeight;
	const float tanHalfFovY = std::tan(camera_.fovAngleY * 0.5f);
	const float pitchSin = std::sin(camera_.rotation_.x);
	const float pitchCos = std::cos(camera_.rotation_.x);
	const Vector3 rayDirection{
		ndcX * tanHalfFovY * camera_.aspectRatio,
		ndcY * tanHalfFovY * pitchCos - pitchSin,
		ndcY * tanHalfFovY * pitchSin + pitchCos};
	if (rayDirection.y >= -0.001f) {
		return;
	}

	// クリック位置から地面(y=0)との交点を求める。
	const float rayDistance = -camera_.translation_.y / rayDirection.y;
	Vector3 targetPosition{
		camera_.translation_.x + rayDirection.x * rayDistance,
		0.0f,
		camera_.translation_.z + rayDirection.z * rayDistance};
	targetPosition.x = std::clamp(targetPosition.x, -178.0f, 178.0f);
	targetPosition.z = std::clamp(targetPosition.z, -358.0f, 358.0f);

	const Vector3 playerPosition = player_->GetWorldPosition();
	float directionX = targetPosition.x - playerPosition.x;
	float directionZ = targetPosition.z - playerPosition.z;
	const float distance = std::sqrt(directionX * directionX + directionZ * directionZ);
	if (distance < 1.0f) {
		return;
	}
	directionX /= distance;
	directionZ /= distance;

	auto projectile = std::make_unique<AramProjectile>();
	projectile->worldTransform.Initialize();
	projectile->worldTransform.scale_ = {1.3f, 1.3f, 1.3f};
	projectile->worldTransform.translation_ = {playerPosition.x, 1.25f, playerPosition.z};
	projectile->objectColor.Initialize();
	projectile->objectColor.SetColor({1.0f, 1.0f, 1.0f, 1.0f});
	projectile->direction = {directionX, 0.0f, directionZ};
	projectile->remainingDistance = distance;
	UpdateWorldTransform(projectile->worldTransform);
	aramProjectiles_.push_back(std::move(projectile));
	aramNormalAttackCooldown_ = kNormalAttackInterval;
	player_->StartTopDownNormalAttack();
}

void GameScene::UpdateAramProjectiles() {
	constexpr float kProjectileSpeed = 1.5f;
	constexpr float kProjectileRadius = 1.3f;
	for (auto it = aramProjectiles_.begin(); it != aramProjectiles_.end();) {
		AramProjectile& projectile = **it;
		const float step = (std::min)(kProjectileSpeed, projectile.remainingDistance);
		projectile.worldTransform.translation_.x += projectile.direction.x * step;
		projectile.worldTransform.translation_.z += projectile.direction.z * step;
		projectile.remainingDistance -= step;
		UpdateWorldTransform(projectile.worldTransform);

		const Vector3& position = projectile.worldTransform.translation_;
		const AABB projectileBounds{
			{position.x - kProjectileRadius, position.y - kProjectileRadius, position.z - kProjectileRadius},
			{position.x + kProjectileRadius, position.y + kProjectileRadius, position.z + kProjectileRadius}};
		bool hitEnemy = false;
		for (Enemy* enemy : enemies_) {
			if (enemy->IsDying() || enemy->IsCollisionDisabled()) {
				continue;
			}
			const AABB enemyBounds = enemy->GetAABB();
			if (IsCollision(projectileBounds, enemyBounds)) {
				// 敵のHPが残っていても、攻撃が命中した時点でヒットSEを鳴らす。
				PlayHammerHitSound();
				const bool killed = enemy->OnProjectileHit();
				CreateHitEffectAtContact(position, enemyBounds);
				if (killed) {
					SpawnAramXpOrb(enemy->GetWorldPosition());
					if (aramStageEnemiesRemaining_ > 0) {
						--aramStageEnemiesRemaining_;
						if (aramStageEnemiesRemaining_ == 0) {
							StartAramGateCinematic();
							aramGateAnimationTimer_ = 0.0f;
						}
					}
				}
				hitEnemy = true;
				break;
			}
		}
		if (!hitEnemy && aramBossActive_) {
			const Vector3 bossPosition = aramBossTransform_.translation_;
			const AABB bossBounds{{bossPosition.x - 9.0f, 0.0f, bossPosition.z - 9.0f},
				{bossPosition.x + 9.0f, 18.0f, bossPosition.z + 9.0f}};
			if (IsCollision(projectileBounds, bossBounds)) {
				PlayHammerHitSound();
				DamageAramBoss(3, position);
				hitEnemy = true;
			}
		}
		if (!hitEnemy) {
			for (const AABB& obstacleBounds : aramObstacleBounds_) {
				if (IsCollision(projectileBounds, obstacleBounds)) {
					hitEnemy = true;
					break;
				}
			}
		}

		if (hitEnemy || projectile.remainingDistance <= 0.0f) {
			it = aramProjectiles_.erase(it);
		} else {
			++it;
		}
	}
}

void GameScene::DrawAramSolo() {
	const bool bossArena = aramBossActive_ || aramBossVictory_;
	if (skydome_) {
		skydome_->Draw(&camera_);
	}
	if (aramLaneModel_) {
		for (const auto& tile : aramLaneTiles_) {
			if (bossArena && (std::abs(tile->translation_.x) > 60.0f || std::abs(tile->translation_.z) > 75.0f)) { continue; }
			aramLaneModel_->Draw(*tile, camera_);
		}
		if (!bossArena) {
			for (const auto& tile : aramShopFloorTiles_) {
				aramLaneModel_->Draw(tile->worldTransform, camera_, &tile->objectColor);
			}
		}
	}
	if (aramCubeModel_) {
		for (const auto& obstacle : aramObstacles_) {
			Model* obstacleModel = obstacle->isRock ? aramRockModel_ : aramCubeModel_;
			if (obstacleModel) {
				obstacleModel->Draw(obstacle->worldTransform, camera_, &obstacle->objectColor);
			}
		}
		for (const auto& orb : aramXpOrbs_) {
			aramCoinModel_->Draw(orb->worldTransform, camera_, &orb->objectColor);
		}
	}
	if (summonedEnemyModel_ && !bossArena) {
		summonedEnemyModel_->Draw(aramShopkeeperTransform_, camera_, &aramShopkeeperColor_);
	}
	if (aramPlayerProjectileModel_) {
		for (const auto& projectile : aramProjectiles_) {
			aramPlayerProjectileModel_->Draw(projectile->worldTransform, camera_, &projectile->objectColor);
		}
	}
	for (const auto& projectile : aramBossProjectiles_) {
		Model* projectileModel = projectile->isSlimeProjectile ? aramSlimeProjectileModel_ : aramProjectileModel_;
		if (projectileModel) {
			projectileModel->Draw(projectile->worldTransform, camera_, &projectile->objectColor);
		}
	}
	if (aramBossRockFallActive_ && aramRockModel_) {
		aramRockModel_->Draw(aramBossRockTransform_, camera_, &aramBossRockColor_);
	}
	Model* aramBossModel = bossBodyModel_ ? bossBodyModel_ : enemyModel_;
	if (bossArena && aramBossModel) {
		WorldTransform visibleBossTransform;
		visibleBossTransform.Initialize();
		visibleBossTransform.scale_ = aramBossTransform_.scale_;
		visibleBossTransform.rotation_ = aramBossTransform_.rotation_;
		visibleBossTransform.translation_ = aramBossTransform_.translation_;
		if (aramBossVictory_) {
			visibleBossTransform.scale_.y *= 0.25f;
			visibleBossTransform.translation_.y = 1.4f;
		}
		UpdateWorldTransform(visibleBossTransform);
		aramBossModel->Draw(visibleBossTransform, camera_, &aramBossColor_);
		// 胴体モデルが地面色に埋もれないよう、地面に接する球状の核を重ねる。
		if (aramProjectileModel_ && !aramBossVictory_) {
			aramBossCoreTransform_.rotation_ = aramBossTransform_.rotation_;
			aramBossCoreTransform_.translation_ = {
				aramBossTransform_.translation_.x,
				8.5f + std::sin(aramElapsedTime_ * 2.5f) * 0.2f,
				aramBossTransform_.translation_.z};
			UpdateWorldTransform(aramBossCoreTransform_);
			aramProjectileModel_->Draw(aramBossCoreTransform_, camera_, &aramBossCoreColor_);
		}

		// 通常ボスと同じ左右の翼もアリーナ上のボス位置に追従させて描画する。
		if (bossBodyModel_ && !aramBossVictory_) {
			const float yaw = visibleBossTransform.rotation_.y;
			const float flap = std::sin(aramElapsedTime_ * 2.8f) * 0.22f;
			const Matrix4x4 attachmentBasis = MakeAffineMatrix(visibleBossTransform.scale_, {0.0f, yaw, 0.0f}, {});
			auto drawArenaBossWing = [&](Model* wingModel, WorldTransform& wingTransform, const Vector3& localOffset, float side) {
				if (!wingModel) {
					return;
				}
				wingTransform.scale_ = visibleBossTransform.scale_;
				wingTransform.scale_.x *= 1.5f * side;
				wingTransform.rotation_ = {0.0f, yaw + (side > 0.0f ? std::numbers::pi_v<float> : 0.0f), flap};
				const Vector3 worldOffset = {
					localOffset.x * attachmentBasis.m[0][0] + localOffset.y * attachmentBasis.m[1][0] + localOffset.z * attachmentBasis.m[2][0],
					localOffset.x * attachmentBasis.m[0][1] + localOffset.y * attachmentBasis.m[1][1] + localOffset.z * attachmentBasis.m[2][1],
					localOffset.x * attachmentBasis.m[0][2] + localOffset.y * attachmentBasis.m[1][2] + localOffset.z * attachmentBasis.m[2][2],
				};
				wingTransform.translation_ = {
					visibleBossTransform.translation_.x + worldOffset.x,
					visibleBossTransform.translation_.y + worldOffset.y,
					visibleBossTransform.translation_.z + worldOffset.z,
				};
				UpdateWorldTransform(wingTransform);
				wingModel->Draw(wingTransform, camera_);
			};
			drawArenaBossWing(bossWingNxModel_, independentWingNxTransform_, {-0.24f, 0.08f, -0.18f}, -1.0f);
			drawArenaBossWing(bossWingPxModel_, independentWingPxTransform_, {0.24f, 0.08f, -0.18f}, 1.0f);
		}
	}
	if (bossArena && aramBossActive_ &&
		(aramBossTelegraphTimer_ > 0.0f || aramBossRockFallActive_ ||
			(aramBossPatternIndex_ == 1 && aramBossVolleyShotsRemaining_ > 0)) && aramProjectileModel_) {
		const float pulse = 0.5f + 0.5f * std::sin(aramElapsedTime_ * 18.0f);
		aramAttackRangeColor_.SetColor({1.0f, 0.035f, 0.015f, 0.26f + pulse * 0.24f});
		if (aramBossPatternIndex_ == 3) {
			aramAttackRangeTransform_.scale_ = {22.0f, 0.045f, 22.0f};
			aramAttackRangeTransform_.rotation_ = {};
			aramAttackRangeTransform_.translation_ = {aramBossAttackTarget_.x, 0.16f, aramBossAttackTarget_.z};
			UpdateWorldTransform(aramAttackRangeTransform_);
			aramProjectileModel_->Draw(aramAttackRangeTransform_, camera_, &aramAttackRangeColor_);
		} else if (aramBossPatternIndex_ == 1 || aramBossPatternIndex_ == 2) {
			const Vector3 start = aramBossTransform_.translation_;
			const float dx = aramBossAttackTarget_.x - start.x;
			const float dz = aramBossAttackTarget_.z - start.z;
			const float length = std::sqrt(dx * dx + dz * dz);
			if (length > 0.001f) {
				aramAttackRangeTransform_.scale_ = {2.0f, 0.04f, length * 0.5f};
				aramAttackRangeTransform_.rotation_ = {0.0f, std::atan2(dx, dz), 0.0f};
				aramAttackRangeTransform_.translation_ = {(start.x + aramBossAttackTarget_.x) * 0.5f, 0.15f,
					(start.z + aramBossAttackTarget_.z) * 0.5f};
				UpdateWorldTransform(aramAttackRangeTransform_);
				aramProjectileModel_->Draw(aramAttackRangeTransform_, camera_, &aramAttackRangeColor_);
			}
		} else if (aramBossPatternIndex_ == 0) {
			for (int i = 0; i < 6; ++i) {
				aramAttackRangeTransform_.scale_ = {8.0f, 0.04f, 8.0f};
				aramAttackRangeTransform_.rotation_ = {};
				aramAttackRangeTransform_.translation_ = {aramBossTransform_.translation_.x + (static_cast<float>(i) - 2.5f) * 14.0f, 0.15f,
					aramBossTransform_.translation_.z + 18.0f};
				UpdateWorldTransform(aramAttackRangeTransform_);
				aramProjectileModel_->Draw(aramAttackRangeTransform_, camera_, &aramAttackRangeColor_);
			}
		}
	}
	// 攻撃予告は、敵から狙った方向へ伸びる細長い赤い帯で表示する。
	if (aramProjectileModel_) {
		for (Enemy* enemy : enemies_) {
			if (!enemy || !enemy->IsTopDownAttackTelegraph()) {
				continue;
			}
			const Vector3 center = enemy->GetWorldPosition();
			const Vector2 direction = enemy->GetTopDownAttackDirection();
			const float range = enemy->GetTopDownAttackRange();
			const float halfRange = range * 0.5f;
			aramAttackRangeTransform_.scale_ = {1.4f, 0.025f, halfRange};
			aramAttackRangeTransform_.rotation_ = {0.0f, std::atan2(direction.x, direction.y), 0.0f};
			aramAttackRangeTransform_.translation_ = {
				center.x + direction.x * halfRange, 0.08f, center.z + direction.y * halfRange};
			UpdateWorldTransform(aramAttackRangeTransform_);
			aramAttackRangeColor_.SetColor({1.0f, 0.08f, 0.04f, 0.42f});
			aramProjectileModel_->Draw(aramAttackRangeTransform_, camera_, &aramAttackRangeColor_);
		}
		if ((aramSkillPending_ || aramSkillVisualTimer_ > 0.0f) && aramSkillVisualIndex_ >= 1) {
			const float progress = aramSkillPending_
				? 1.0f - aramSkillPendingTimer_ / aramSkillPendingDuration_
				: 1.0f - aramSkillVisualTimer_ / 0.65f;
			const float pulseScale = aramSkillPending_ ? 0.58f + 0.16f * progress : 0.78f + 0.22f * progress;
			const float alpha = aramSkillPending_ ? 0.18f + 0.18f * progress : 0.52f * (1.0f - progress);
			aramAttackRangeTransform_.scale_ = {
				aramSkillVisualRadius_ * pulseScale, 0.035f, aramSkillVisualRadius_ * pulseScale};
			aramAttackRangeTransform_.rotation_ = {};
			aramAttackRangeTransform_.translation_ = {
				aramSkillVisualPosition_.x, 0.12f, aramSkillVisualPosition_.z};
			UpdateWorldTransform(aramAttackRangeTransform_);
			const Vector4 skillColor = aramSkillVisualIndex_ == 1
				? Vector4{0.08f, 0.62f, 1.0f, alpha}
				: Vector4{1.0f, 0.25f, 0.04f, alpha};
			aramAttackRangeColor_.SetColor(skillColor);
			aramProjectileModel_->Draw(aramAttackRangeTransform_, camera_, &aramAttackRangeColor_);
		}
	}
	for (Enemy* enemy : enemies_) {
		if (enemy) {
			enemy->Draw(&camera_);
		}
	}
	for (HitEffect* effect : hitEffects_) {
		effect->Draw();
	}
	if (player_ && phase_ != Phase::kDeath) {
		player_->Draw(&camera_);
	}
}

void GameScene::DrawAramHud() {
	if (aramShopOpen_ || (aramBossVictory_ && phase_ == Phase::kStageClear)) {
		return;
	}
	const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	constexpr float panelWidth = 640.0f;
	constexpr float panelHeight = 108.0f;
	const float panelX = (screenWidth - panelWidth) * 0.5f;
	const float panelY = screenHeight - panelHeight - 12.0f;
	const bool shopInRange = aramGateOpen_ && IsPlayerNearAramShop();
	float shopMarkerX = 0.0f;
	float shopMarkerY = 0.0f;
	float shopArrowRotation = 0.0f;
	if (aramGateOpen_ && !shopInRange && player_) {
		const Vector3 playerPosition = player_->GetWorldPosition();
		const float dx = aramShopkeeperTransform_.translation_.x - playerPosition.x;
		const float dz = aramShopkeeperTransform_.translation_.z - playerPosition.z;
		const float projectedX = dx;
		const float projectedY = -dz * std::sin(camera_.rotation_.x);
		const float directionLength = std::sqrt(projectedX * projectedX + projectedY * projectedY);
		if (directionLength > 0.001f) {
			const float nx = projectedX / directionLength;
			const float ny = projectedY / directionLength;
			const float markerDistance = (std::min)(screenWidth, screenHeight) * 0.37f;
			shopMarkerX = std::clamp(screenWidth * 0.5f + nx * markerDistance, 38.0f, screenWidth - 86.0f);
			shopMarkerY = std::clamp(screenHeight * 0.5f + ny * markerDistance, 42.0f, panelY - 38.0f);
			shopArrowRotation = std::atan2(nx, -ny);
		}
	}
	constexpr float slotWidth = 156.0f;
	constexpr float slotGap = 8.0f;
	const float slotsX = panelX + 146.0f;
	const Vector2 mousePosition = Input::GetInstance()->GetMousePosition();
	int hoveredSkillIndex = -1;
	for (int i = 0; i < 3; ++i) {
		const float slotX = slotsX + i * (slotWidth + slotGap);
		if (mousePosition.x >= slotX && mousePosition.x <= slotX + slotWidth &&
			mousePosition.y >= panelY + 8.0f && mousePosition.y <= panelY + panelHeight - 8.0f) {
			hoveredSkillIndex = i;
			break;
		}
	}

	Sprite::PreDraw();
	aramHudPanelSprite_->SetPosition({panelX, panelY});
	aramHudPanelSprite_->SetSize({panelWidth, panelHeight});
	aramHudPanelSprite_->SetColor({0.025f, 0.035f, 0.055f, 0.92f});
	aramHudPanelSprite_->Draw();
	const float enemyCounterWidth = 184.0f;
	const float enemyCounterHeight = 78.0f;
	const float enemyCounterX = (screenWidth - enemyCounterWidth) * 0.5f;
	const float enemyCounterY = 12.0f;
	if (!aramBossActive_) {
		aramEnemyCounterFrameSprite_->SetPosition({enemyCounterX, enemyCounterY});
		aramEnemyCounterFrameSprite_->SetSize({enemyCounterWidth, enemyCounterHeight});
		aramEnemyCounterFrameSprite_->Draw();
		aramEnemyCounterPanelSprite_->SetPosition({enemyCounterX + 3.0f, enemyCounterY + 3.0f});
		aramEnemyCounterPanelSprite_->SetSize({enemyCounterWidth - 6.0f, enemyCounterHeight - 6.0f});
		aramEnemyCounterPanelSprite_->Draw();
		aramEnemyCounterLabelSprite_->SetPosition({enemyCounterX + 36.0f, enemyCounterY + 3.0f});
		aramEnemyCounterLabelSprite_->SetSize({enemyCounterWidth - 72.0f, 24.0f});
		aramEnemyCounterLabelSprite_->SetColor({1.0f, 0.9f, 0.64f, 1.0f});
		aramEnemyCounterLabelSprite_->Draw();
	} else {
		// 通常ボス戦と同じネームプレート付きの装飾フレームを使う。
		const float scale = (std::min)(screenWidth / 1280.0f, screenHeight / 720.0f);
		const float barWidth = 720.0f * scale;
		const float barHeight = 56.0f * scale;
		const float barX = (screenWidth - barWidth) * 0.5f;
		const float barY = 60.0f * scale + (screenHeight - 720.0f * scale) * 0.5f;
		const float nameWidth = 410.0f * scale;
		const float nameHeight = 44.0f * scale;
		const float nameX = (screenWidth - nameWidth) * 0.5f;
		const float viewportOffsetY = (screenHeight - 720.0f * scale) * 0.5f;
		if (bossNameSprite_) {
			bossNameSprite_->SetPosition({nameX, 8.0f * scale + viewportOffsetY});
			bossNameSprite_->SetSize({nameWidth, nameHeight});
			bossNameSprite_->Draw();
		}
		bossHpBarFrameSprite_->SetPosition({barX, barY});
		bossHpBarFrameSprite_->SetSize({barWidth, barHeight});
		bossHpBarFrameSprite_->Draw();
		const float fillRatio = std::clamp(static_cast<float>(aramBossHp_) / static_cast<float>(kAramBossMaxHp), 0.0f, 1.0f);
		const float fillWidth = (barWidth - 68.0f * scale) * fillRatio;
		bossHpBarFillSprite_->SetPosition({barX + 34.0f * scale, barY + 10.0f * scale});
		bossHpBarFillSprite_->SetSize({fillWidth, 36.0f * scale});
		bossHpBarFillSprite_->SetColor({0.95f, 0.12f, 0.12f, 1.0f});
		if (fillWidth > 0.0f) {
			bossHpBarFillSprite_->Draw();
		}
	}
	for (int i = 0; i < 3; ++i) {
		const float slotX = slotsX + i * (slotWidth + slotGap);
		aramHudSkillSlotSprites_[i]->SetPosition({slotX, panelY + 8.0f});
		aramHudSkillSlotSprites_[i]->SetSize({slotWidth, panelHeight - 16.0f});
		const float cooldownScale = 1.0f - 0.1f * aramCooldownReductionLevel_;
		const float cooldownLengths[3] = {18.0f * cooldownScale, 8.0f * cooldownScale, 30.0f * cooldownScale};
		const float recharge = std::clamp(1.0f - aramSkillCooldowns_[i] / cooldownLengths[i], 0.0f, 1.0f);
		const bool ready = recharge >= 1.0f;
		aramHudSkillSlotSprites_[i]->SetColor(ready ? Vector4{0.075f, 0.105f, 0.15f, 0.98f} : Vector4{0.045f, 0.055f, 0.075f, 0.98f});
		aramHudSkillSlotSprites_[i]->Draw();
		constexpr float iconXOffset = 48.0f;
		constexpr float iconYOffset = 17.0f;
		constexpr float iconSize = 60.0f;
		constexpr float iconTextureSize = 128.0f;
		const float iconX = slotX + iconXOffset;
		const float iconY = panelY + iconYOffset;
		// クールタイム中は暗いアイコンを下地にし、回復した分だけ下から元の色で満たす。
		aramHudSkillIconSprites_[i]->SetPosition({iconX, iconY});
		aramHudSkillIconSprites_[i]->SetSize({iconSize, iconSize});
		aramHudSkillIconSprites_[i]->SetTextureRect({0.0f, 0.0f}, {iconTextureSize, iconTextureSize});
		aramHudSkillIconSprites_[i]->SetColor(ready ? Vector4{1.0f, 1.0f, 1.0f, 1.0f} : Vector4{0.24f, 0.27f, 0.34f, 1.0f});
		aramHudSkillIconSprites_[i]->Draw();
		if (!ready && recharge > 0.0f) {
			const float fillHeight = iconTextureSize * recharge;
			const float fillTop = iconTextureSize - fillHeight;
			aramHudSkillRechargeSprites_[i]->SetPosition({iconX, iconY + iconSize * (1.0f - recharge)});
			aramHudSkillRechargeSprites_[i]->SetSize({iconSize, iconSize * recharge});
			aramHudSkillRechargeSprites_[i]->SetTextureRect({0.0f, fillTop}, {iconTextureSize, fillHeight});
			aramHudSkillRechargeSprites_[i]->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
			aramHudSkillRechargeSprites_[i]->Draw();
		}
		for (int pip = 0; pip < 3; ++pip) {
			Sprite* levelPip = aramHudUpgradePips_[i][pip];
			levelPip->SetPosition({slotX + 66.0f + pip * 12.0f, panelY + 82.0f});
			levelPip->SetSize({7.0f, 7.0f});
			levelPip->SetColor(pip < aramSkillUpgradeLevels_[i]
				? Vector4{1.0f, 0.72f, 0.24f, 1.0f}
				: Vector4{0.20f, 0.24f, 0.31f, 1.0f});
			levelPip->Draw();
		}
	}
	for (int i = 0; player_ && i < player_->GetCurrentMaxHP(); ++i) {
		if (playerHpSprites_[i]) {
			playerHpSprites_[i]->SetPosition({panelX + 8.0f + i * 16.0f, panelY + 55.0f});
			playerHpSprites_[i]->SetSize({22.0f, 22.0f});
			playerHpSprites_[i]->SetColor(i < player_->GetHP() ? Vector4{1.0f, 1.0f, 1.0f, 1.0f} : Vector4{0.28f, 0.28f, 0.34f, 0.85f});
			playerHpSprites_[i]->Draw();
		}
	}
	aramShopCoinSprite_->SetPosition({panelX + 9.0f, panelY + 77.0f});
	aramShopCoinSprite_->SetSize({26.0f, 26.0f});
	aramShopCoinSprite_->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
	aramShopCoinSprite_->Draw();
	if (aramGateOpen_) {
		const float pulse = (std::sin(aramElapsedTime_ * 5.0f) + 1.0f) * 0.5f;
		if (shopInRange && aramShopSpacePromptSprite_) {
			aramShopSpacePromptSprite_->SetPosition({screenWidth * 0.5f - 90.0f, panelY - 49.0f});
			aramShopSpacePromptSprite_->SetSize({180.0f, 48.0f});
			aramShopSpacePromptSprite_->SetColor({1.0f, 0.84f + pulse * 0.16f, 0.62f + pulse * 0.38f, 0.9f + pulse * 0.1f});
			aramShopSpacePromptSprite_->Draw();
		}
		if (!shopInRange && aramShopArrowSprite_) {
			aramShopArrowSprite_->SetAnchorPoint({0.5f, 0.5f});
			aramShopArrowSprite_->SetPosition({shopMarkerX, shopMarkerY - 3.0f});
			aramShopArrowSprite_->SetSize({42.0f, 42.0f});
			aramShopArrowSprite_->SetRotation(shopArrowRotation);
			aramShopArrowSprite_->SetColor({1.0f, 0.93f, 0.73f, 1.0f});
			aramShopArrowSprite_->Draw();
		}
	}
	Sprite::PostDraw();
	aramUiTextIndex_ = 0;
	Sprite::PreDraw();
	DrawAramText(std::to_string(aramGold_), panelX + 42.0f, panelY + 60.0f, 2.65f);
	DrawAramText("Q", slotsX + 10.0f, panelY + 10.0f, 2.0f);
	DrawAramText("E", slotsX + slotWidth + slotGap + 10.0f, panelY + 10.0f, 2.0f);
	DrawAramText("R", slotsX + 2.0f * (slotWidth + slotGap) + 10.0f, panelY + 10.0f, 2.0f);
	DrawAramText("STAGE " + std::to_string(aramStageNumber_), 22.0f, 27.0f, 1.25f);
	if (!aramBossActive_) {
		const std::string enemiesRemaining = std::to_string((std::max)(0, aramStageEnemiesRemaining_));
		constexpr float enemyDigitWidth = 28.0f;
		constexpr float enemyDigitHeight = 38.0f;
		constexpr float enemyDigitAdvance = 18.0f;
		const float enemyDigitsWidth = enemyDigitWidth + (static_cast<float>(enemiesRemaining.size()) - 1.0f) * enemyDigitAdvance;
		const float enemyDigitsX = enemyCounterX + (enemyCounterWidth - enemyDigitsWidth) * 0.5f;
		for (std::size_t i = 0; i < enemiesRemaining.size() && i < std::size(aramEnemyCounterDigitSprites_); ++i) {
			Sprite* digitSprite = aramEnemyCounterDigitSprites_[i];
			if (!digitSprite) { continue; }
			const int digit = enemiesRemaining[i] - '0';
			digitSprite->SetTextureRect({static_cast<float>(digit * 64), 0.0f}, {64.0f, 80.0f});
			digitSprite->SetPosition({enemyDigitsX + static_cast<float>(i) * enemyDigitAdvance, enemyCounterY + 36.0f});
			digitSprite->SetSize({enemyDigitWidth, enemyDigitHeight});
			digitSprite->SetColor({1.0f, 0.98f, 0.87f, 1.0f});
			digitSprite->Draw();
		}
	}
	if (aramStageBannerTimer_ > 0.0f) {
		DrawAramText("STAGE " + std::to_string(aramStageNumber_), screenWidth * 0.5f - 86.0f, screenHeight * 0.28f, 2.0f);
	}
	Sprite::PostDraw();
	if (hoveredSkillIndex >= 0 && aramHudSkillTooltipSprites_[hoveredSkillIndex]) {
		const float tooltipWidth = 300.0f;
		const float tooltipHeight = 56.0f;
		const float tooltipX = std::clamp(
			slotsX + hoveredSkillIndex * (slotWidth + slotGap) + (slotWidth - tooltipWidth) * 0.5f,
			8.0f, screenWidth - tooltipWidth - 8.0f);
		const float tooltipY = (std::max)(8.0f, panelY - tooltipHeight - 8.0f);
		Sprite::PreDraw();
		aramHudSkillTooltipSprites_[hoveredSkillIndex]->SetPosition({tooltipX, tooltipY});
		aramHudSkillTooltipSprites_[hoveredSkillIndex]->SetSize({tooltipWidth, tooltipHeight});
		aramHudSkillTooltipSprites_[hoveredSkillIndex]->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
		aramHudSkillTooltipSprites_[hoveredSkillIndex]->Draw();
		Sprite::PostDraw();
	}
}

void GameScene::DrawAramText(const std::string& text, float x, float y, float scale) {
	float cursorX = x;
	float cursorY = y;
	// Yusei Magicから生成した字形atlasを使い、ゲーム内の動的文字を描画する。
	constexpr float glyphWidth = 9.0f;
	constexpr float glyphHeight = 18.0f;
	constexpr float glyphTextureWidth = 18.0f;
	constexpr float glyphTextureHeight = 36.0f;
	for (unsigned char character : text) {
		if (character == '\n') {
			cursorX = x;
			cursorY += glyphHeight * scale;
			continue;
		}
		if (character < 32 || character > 127) {
			cursorX += glyphWidth * scale;
			continue;
		}
		if (aramUiTextIndex_ >= aramUiTextSprites_.size()) {
			break;
		}
		Sprite* glyph = aramUiTextSprites_[aramUiTextIndex_++];
		if (!glyph) {
			cursorX += glyphWidth * scale;
			continue;
		}
		const int glyphIndex = static_cast<int>(character) - 32;
		const int column = glyphIndex % DebugText::kFontLineCount;
		const int row = glyphIndex / DebugText::kFontLineCount;
		glyph->SetTextureRect({static_cast<float>(column) * glyphTextureWidth, static_cast<float>(row) * glyphTextureHeight}, {glyphTextureWidth, glyphTextureHeight});
		glyph->SetPosition({cursorX, cursorY});
		glyph->SetSize({glyphWidth * scale, glyphHeight * scale});
		glyph->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
		glyph->Draw();
		cursorX += glyphWidth * scale;
	}
}

void GameScene::DrawAramShop() {
	if (!aramShopOpen_) {
		return;
	}
	const float width = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float height = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	Sprite::PreDraw();
	aramShopOverlaySprite_->SetPosition({0.0f, 0.0f});
	aramShopOverlaySprite_->SetSize({width, height});
	aramShopOverlaySprite_->Draw();
	aramShopPanelSprite_->SetPosition({width * 0.08f, height * 0.13f});
	aramShopPanelSprite_->SetSize({width * 0.84f, height * 0.74f});
	aramShopPanelSprite_->Draw();
	constexpr int kColumns = 3;
	const float cardWidth = width * 0.235f;
	const float cardHeight = height * 0.245f;
	const float cardGapX = width * 0.035f;
	const float cardGapY = height * 0.025f;
	const float firstY = height * 0.235f;
	const float startX = (width - (cardWidth * kColumns + cardGapX * (kColumns - 1))) * 0.5f;
	constexpr int costs[6] = {20, 35, 60, 40, 50, 15};
	const bool maxed[6] = {
		aramSkillUpgradeLevels_[0] >= 3,
		aramSkillUpgradeLevels_[1] >= 3,
		aramSkillUpgradeLevels_[2] >= 3,
		aramMoveSpeedUpgradeLevel_ >= 5,
		aramCooldownReductionLevel_ >= 5,
		player_ && player_->GetHP() >= player_->GetCurrentMaxHP()};
	for (int i = 0; i < 6; ++i) {
		const float x = startX + (i % kColumns) * (cardWidth + cardGapX);
		const float y = firstY + (i / kColumns) * (cardHeight + cardGapY);
		if (i == aramShopSelection_) {
			aramShopSelectionSprite_->SetPosition({x - 5.0f, y - 5.0f});
			aramShopSelectionSprite_->SetSize({cardWidth + 10.0f, cardHeight + 10.0f});
			aramShopSelectionSprite_->Draw();
		}
		aramShopCardSprites_[i]->SetPosition({x, y});
		aramShopCardSprites_[i]->SetSize({cardWidth, cardHeight});
		aramShopCardSprites_[i]->Draw();
		aramShopItemIconSprites_[i]->SetPosition({x + cardWidth * 0.5f - 30.0f, y + 13.0f});
		aramShopItemIconSprites_[i]->SetSize({60.0f, 60.0f});
		aramShopItemIconSprites_[i]->SetColor(maxed[i] ? Vector4{0.42f, 0.45f, 0.48f, 1.0f} : Vector4{1.0f, 1.0f, 1.0f, 1.0f});
		aramShopItemIconSprites_[i]->Draw();
	}
	Sprite::PostDraw();
	aramUiTextIndex_ = 0;
	Sprite::PreDraw();
	aramShopTitleSprite_->SetPosition({width * 0.405f, height * 0.145f});
	aramShopTitleSprite_->SetSize({width * 0.19f, height * 0.065f});
	aramShopTitleSprite_->Draw();
	aramShopOwnedLabelSprite_->SetPosition({width * 0.65f, height * 0.17f});
	aramShopOwnedLabelSprite_->SetSize({width * 0.07f, height * 0.034f});
	aramShopOwnedLabelSprite_->Draw();
	aramShopCoinSprite_->SetPosition({width * 0.724f, height * 0.165f});
	aramShopCoinSprite_->SetSize({26.0f, 26.0f});
	aramShopCoinSprite_->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
	aramShopCoinSprite_->Draw();
	DrawAramText("x", width * 0.747f, height * 0.165f, 2.1f);
	DrawAramText(std::to_string(aramGold_), width * 0.77f, height * 0.15f, 2.8f);
	for (int i = 0; i < 6; ++i) {
		const float x = startX + (i % kColumns) * (cardWidth + cardGapX);
		const float y = firstY + (i / kColumns) * (cardHeight + cardGapY);
	aramShopItemNameSprites_[i]->SetPosition({x + 12.0f, y + 78.0f});
	aramShopItemNameSprites_[i]->SetSize({cardWidth - 24.0f, 23.0f});
	aramShopItemNameSprites_[i]->Draw();
		const std::string costText = std::to_string(costs[i]);
		constexpr float costScale = 2.8f;
		constexpr float multiplyScale = 2.1f;
		const float costGroupWidth = 24.0f + 6.0f + 9.0f * multiplyScale + 4.0f + static_cast<float>(costText.size()) * 9.0f * costScale;
		const float costGroupX = x + (cardWidth - costGroupWidth) * 0.5f;
		aramShopPriceCoinSprites_[i]->SetPosition({costGroupX, y + 106.0f});
		aramShopPriceCoinSprites_[i]->SetSize({24.0f, 24.0f});
		aramShopPriceCoinSprites_[i]->SetColor(aramGold_ >= costs[i] && !maxed[i] ? Vector4{1.0f, 1.0f, 1.0f, 1.0f} : Vector4{0.48f, 0.48f, 0.5f, 1.0f});
		aramShopPriceCoinSprites_[i]->Draw();
		DrawAramText("x", costGroupX + 30.0f, y + 102.0f, multiplyScale);
		DrawAramText(costText, costGroupX + 30.0f + 9.0f * multiplyScale + 4.0f, y + 89.0f, costScale);
		if (i == 5) {
			if (maxed[i]) {
				aramShopFullHpLabelSprite_->SetPosition({x + 12.0f, y + 137.0f});
				aramShopFullHpLabelSprite_->SetSize({66.0f, 19.0f});
				aramShopFullHpLabelSprite_->Draw();
			}
		} else if (maxed[i]) {
			aramShopMaxLabelSprite_->SetPosition({x + 12.0f, y + 137.0f});
			aramShopMaxLabelSprite_->SetSize({48.0f, 19.0f});
			aramShopMaxLabelSprite_->Draw();
		} else {
			aramShopUpgradeLabelSprite_->SetPosition({x + 12.0f, y + 137.0f});
			aramShopUpgradeLabelSprite_->SetSize({45.0f, 19.0f});
			aramShopUpgradeLabelSprite_->Draw();
			const int level = i < 3 ? aramSkillUpgradeLevels_[i] : (i == 3 ? aramMoveSpeedUpgradeLevel_ : (i == 4 ? aramCooldownReductionLevel_ : aramMoveSpeedSmallUpgradeLevel_));
			const int levelMax = i < 3 ? 3 : 5;
			DrawAramText(std::to_string(level) + "/" + std::to_string(levelMax), x + 62.0f, y + 140.0f, 0.72f);
		}
	}
	aramShopItemDescriptionSprites_[aramShopSelection_]->SetPosition({width * 0.18f, height * 0.775f});
	aramShopItemDescriptionSprites_[aramShopSelection_]->SetSize({width * 0.64f, height * 0.05f});
	aramShopItemDescriptionSprites_[aramShopSelection_]->Draw();
	aramShopHelpSprite_->SetPosition({width * 0.12f, height * 0.825f});
	aramShopHelpSprite_->SetSize({width * 0.76f, height * 0.04f});
	aramShopHelpSprite_->Draw();
	Sprite::PostDraw();
}

void GameScene::DrawAramGameOver(bool gameClear) {
	const float width = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float height = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	const float panelX = width * 0.22f;
	const float panelY = height * 0.18f;
	const float panelWidth = width * 0.56f;
	const float panelHeight = height * 0.66f;
	const float optionX = width * 0.30f;
	const float optionWidth = width * 0.40f;
	const float optionHeight = height * 0.095f;
	const int optionCount = gameClear ? 1 : 3;

	Sprite::PreDraw();
	gameOverShadeSprite_->SetPosition({0.0f, 0.0f});
	gameOverShadeSprite_->SetSize({width, height});
	gameOverShadeSprite_->Draw();
	gameOverPanelSprite_->SetPosition({panelX, panelY});
	gameOverPanelSprite_->SetSize({panelWidth, panelHeight});
	gameOverPanelSprite_->SetColor({0.035f, 0.075f, 0.11f, 0.98f});
	gameOverPanelSprite_->Draw();
	if (gameClear) {
		if (gameClearTitleSprite_) {
			gameClearTitleSprite_->SetPosition({width * 0.32f, height * 0.29f});
			gameClearTitleSprite_->SetSize({width * 0.36f, height * 0.12f});
			gameClearTitleSprite_->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
			gameClearTitleSprite_->Draw();
		}
	} else {
		gameOverTitleSprite_->SetPosition({width * 0.32f, height * 0.25f});
		gameOverTitleSprite_->SetSize({width * 0.36f, height * 0.12f});
		gameOverTitleSprite_->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
		gameOverTitleSprite_->Draw();
	}

	for (int i = 0; i < optionCount; ++i) {
		const int optionIndex = gameClear ? 2 : i;
		const float y = gameClear ? height * 0.54f : height * 0.44f + i * (optionHeight + height * 0.025f);
		if (i == clearMenuSelection_) {
			gameOverSelectionSprite_->SetPosition({optionX - 4.0f, y - 4.0f});
			gameOverSelectionSprite_->SetSize({optionWidth + 8.0f, optionHeight + 8.0f});
			gameOverSelectionSprite_->Draw();
		}
		gameOverPanelSprite_->SetPosition({optionX, y});
		gameOverPanelSprite_->SetSize({optionWidth, optionHeight});
		gameOverPanelSprite_->SetColor(i == clearMenuSelection_
			? Vector4{0.12f, 0.18f, 0.22f, 1.0f}
			: Vector4{0.07f, 0.11f, 0.14f, 1.0f});
		gameOverPanelSprite_->Draw();
		gameOverOptionSprites_[optionIndex]->SetPosition({optionX + optionWidth * 0.12f, y + optionHeight * 0.13f});
		gameOverOptionSprites_[optionIndex]->SetSize({optionWidth * 0.76f, optionHeight * 0.74f});
		const bool unavailableShop = optionIndex == 1 && !aramShopCheckpointAvailable_;
		gameOverOptionSprites_[optionIndex]->SetColor(unavailableShop ? Vector4{0.43f, 0.43f, 0.46f, 0.75f} : Vector4{1.0f, 1.0f, 1.0f, 1.0f});
		gameOverOptionSprites_[optionIndex]->Draw();
	}
	Sprite::PostDraw();
}

GameScene::ShopCheckpoint GameScene::GetShopCheckpoint() const {
	ShopCheckpoint checkpoint;
	checkpoint.available = aramShopCheckpointAvailable_;
	checkpoint.stageNumber = aramCheckpointStageNumber_;
	checkpoint.gold = aramGold_;
	for (int i = 0; i < 3; ++i) {
		checkpoint.skillUpgradeLevels[i] = aramSkillUpgradeLevels_[i];
	}
	checkpoint.cooldownReductionLevel = aramCooldownReductionLevel_;
	checkpoint.maxHpUpgradeLevel = aramMaxHpUpgradeLevel_;
	checkpoint.moveSpeedUpgradeLevel = aramMoveSpeedUpgradeLevel_;
	checkpoint.moveSpeedSmallUpgradeLevel = 0;
	checkpoint.level = aramLevel_;
	checkpoint.experience = aramExperience_;
	if (player_) {
		checkpoint.maxHp = player_->GetCurrentMaxHP();
		// ショップから再開するときは立て直せるようHPを全回復する。
		checkpoint.hp = checkpoint.maxHp;
	}
	return checkpoint;
}

GameScene::~GameScene() {
	StopGameBgm();
	delete modelBlock_;
	delete aramCubeModel_;
	delete aramCoinModel_;
	delete aramRockModel_;
	delete aramProjectileModel_;
	delete aramPlayerProjectileModel_;
	delete aramSlimeProjectileModel_;
	delete aramLaneModel_;
	delete modelBossBullet_;
	delete modelForestTree_;
	delete modelForestGrass_;
	delete modelSummonMagicCircle_;
	delete skydome_;
	delete modelSkyDome_;
	delete debugCamera_;
	delete mapChipField_;
	delete enemyModel_;
	delete summonedEnemyModel_;
	delete boss_;
	for (EnemyBullet* bullet : enemyBullets_) {
		delete bullet;
	}
	enemyBullets_.clear();
	delete player_;
	delete Playermodel;
	delete modelPlayerBody_;
	delete modelPlayerLeftLeg_;
	delete modelPlayerRightLeg_;
	delete modelPlayerHammer_;
	delete deathParticles_;
	delete fade_;
	delete modelHitEffect_;
	delete modelHitSpike_;
	delete modelHitStar_;
	delete bossTackleWarningSprite_;
	delete bossAttackAlertSprite_;
	delete bossNameSprite_;
	delete bossHpBarFrameSprite_;
	delete bossHpBarFillSprite_;
	delete dodgeCooldownFrameSprite_;
	delete dodgeCooldownBackSprite_;
	delete dodgeCooldownFillSprite_;
	for (Sprite* heartSprite : playerHpSprites_) { delete heartSprite; }
	delete clearBackgroundShadeSprite_;
	delete aramShopOverlaySprite_;
	delete aramShopPanelSprite_;
	delete aramShopSelectionSprite_;
	delete aramShopArrowSprite_;
	delete aramShopSpacePromptSprite_;
	delete aramEnemyCounterFrameSprite_;
	delete aramEnemyCounterPanelSprite_;
	delete aramEnemyCounterLabelSprite_;
	for (Sprite* digitSprite : aramEnemyCounterDigitSprites_) { delete digitSprite; }
	delete aramShopCoinSprite_;
	for (Sprite* priceCoin : aramShopPriceCoinSprites_) { delete priceCoin; }
	delete aramShopTitleSprite_;
	delete aramShopOwnedLabelSprite_;
	delete aramShopUpgradeLabelSprite_;
	delete aramShopMaxLabelSprite_;
	delete aramShopFullHpLabelSprite_;
	delete aramShopHelpSprite_;
	delete gameOverShadeSprite_;
	delete gameOverPanelSprite_;
	delete gameOverTitleSprite_;
	delete gameClearTitleSprite_;
	delete gameOverSelectionSprite_;
	for (Sprite* option : gameOverOptionSprites_) { delete option; }
	delete aramHudPanelSprite_;
	for (Sprite* tooltip : aramHudSkillTooltipSprites_) { delete tooltip; }
	for (Sprite* card : aramShopCardSprites_) { delete card; }
	for (Sprite* icon : aramShopItemIconSprites_) { delete icon; }
	for (Sprite* label : aramShopItemNameSprites_) { delete label; }
	for (Sprite* description : aramShopItemDescriptionSprites_) { delete description; }
	for (Sprite* slot : aramHudSkillSlotSprites_) { delete slot; }
	for (Sprite* icon : aramHudSkillIconSprites_) { delete icon; }
	for (Sprite* icon : aramHudSkillRechargeSprites_) { delete icon; }
	for (auto& skillPips : aramHudUpgradePips_) {
		for (Sprite* pip : skillPips) { delete pip; }
	}
	for (Sprite* textSprite : aramUiTextSprites_) { delete textSprite; }
	for (Sprite* clearSprite : clearMenuSprites_) { delete clearSprite; }
	for (Sprite* digitSprite : clearTimeDigitSprites_) { delete digitSprite; }
	for (Sprite* pauseSprite : pauseMenuSprites_) {
		delete pauseSprite;
	}

	for (Enemy* enemy : enemies_) {
		delete enemy; // メモリを1体ずつ解放
	}
	enemies_.clear(); // リスト自体を空っぽにする

	// シールドエネミーのメモリ解放
	for (ShieldEnemy* shieldEnemy : shieldEnemies_) {
		delete shieldEnemy;
	}

	for (HitEffect* effect : hitEffects_) {
		delete effect; // メモリから1つずつ削除する
	}
	hitEffects_.clear(); // リストの要素の殻を空っぽにする

	for (GuardEffect* effect : guardEffects_) {
		delete effect;
	}
	guardEffects_.clear(); // リストの要素の殻を空っぽにする


	for(std::vector<WorldTransform*>& worldTransformBlockLine : worldTransformBlocks_) {

		for (WorldTransform* worldTransformBlock : worldTransformBlockLine) {
			delete worldTransformBlock;
		}
	}
	worldTransformBlocks_.clear();
	forestBackgroundBlocks_.clear();

}

void GameScene::GenerateFieldObjects() {
	// 既存のデータをクリア（念のため）
	for (auto& line : worldTransformBlocks_) {
		for (auto& block : line) {
			delete block;
		}
	}
	worldTransformBlocks_.clear();

	// マップチップの縦・横サイズに合わせてリサイズ
	// ※MapChipField::kNumBlockVertical などを public にしている前提
	const uint32_t initialColumnCount = mapChipField_->GetGeneratedColumnCount();
	worldTransformBlocks_.resize(MapChipField::kNumBlockVertical);
	for (uint32_t i = 0; i < MapChipField::kNumBlockVertical; ++i) {
		worldTransformBlocks_[i].resize(initialColumnCount);
		for (uint32_t j = 0; j < initialColumnCount; ++j) {

			// マップチップの種別を取得
			MapChipType chipType = mapChipField_->GetMapChipTypeByIndex(j, i);

			// 種別に応じて生成するオブジェクトを分岐する
			switch (chipType) {
			case MapChipType::kBlock: //  ブロックの場合
				if (kCameraOnlyView) {
					// トップダウン用の床と障害物を別に描くため、旧ステージの
					// 非表示ブロック用GPU定数バッファは作らない。
					worldTransformBlocks_[i][j] = nullptr;
					break;
				}
				worldTransformBlocks_[i][j] = new KamataEngine::WorldTransform();
				worldTransformBlocks_[i][j]->Initialize();

				{
					// ブロックの位置を設定
					::Vector3 pos = mapChipField_->GetMapChipPositionByIndex(j, i);
					worldTransformBlocks_[i][j]->translation_.x = pos.x;
					worldTransformBlocks_[i][j]->translation_.y = pos.y;
					worldTransformBlocks_[i][j]->translation_.z = pos.z;
				}

				// ブロックのサイズを設定
				worldTransformBlocks_[i][j]->scale_ = {MapChipField::kBlockWidth, MapChipField::kBlockHeight, MapChipField::kBlockWidth};
				break;

			case MapChipType::kPlayer: { // 🏃 プレイヤーの場合
				// 自キャラを二重に配置しようとしていないかチェック
				assert(player_ == nullptr && "自キャラを二重に配置しようとしています");

				// 自キャラの生成
				player_ = new Player();

				// 座標をマップチップ番号（j:横、i:縦）から計算して取得
				Vector3 playerPosition = kCameraOnlyView
					? Vector3{0.0f, 1.5f, aramResumeFromShop_ ? 195.0f : -180.0f}
					: mapChipField_->GetMapChipPositionByIndex(j, i);

				// 座標を指定してキャラの初期化
				player_->Initialize(modelPlayerBody_, modelPlayerLeftLeg_, modelPlayerRightLeg_, modelPlayerHammer_, &camera_, playerPosition);//学校のスライドには書いてない

				// 自キャラにマップチップ情報をセット
				player_->SetMapChipField(mapChipField_);
				if (kCameraOnlyView) {
					player_->SetTopDownGroundMode(1.5f);
					player_->SetTopDownObstacles(&aramObstacleBounds_);
				}

				// プレイヤーがいるマスはブロックではないので nullptr を入れる←これも学校のスライドには書いてない
				worldTransformBlocks_[i][j] = nullptr;
				break;
			}

			case MapChipType::kEnemy: {
				if (kCameraOnlyView) {
					worldTransformBlocks_[i][j] = nullptr;
					break;
				}
				// サブID（0か1か）を取得
				uint8_t subID = mapChipField_->GetMapChipSubIDByIndex(j, i);

				// スライドの指示通り、敵のcase分だけで関数化したものを呼び出す
				GenerateEnemyFromMapChip(subID, j, i);

				// 敵がいるマスはブロックではないので nullptr を入れる
				worldTransformBlocks_[i][j] = nullptr;
				break;
			}

			case MapChipType::kBlank:  //  空白の場合
			default:                   // その他（何もない場所）
				// ブロックの表示オブジェクトは生成しない（nullptrで埋める）
				worldTransformBlocks_[i][j] = nullptr;
				break;

			}
		}
	}
	generatedBlockColumnCount_ = initialColumnCount;
}

void GameScene::AppendGeneratedFieldColumns() {
	const uint32_t targetColumnCount = mapChipField_->GetGeneratedColumnCount();
	for (uint32_t column = generatedBlockColumnCount_; column < targetColumnCount; ++column) {
		for (uint32_t row = 0; row < MapChipField::kNumBlockVertical; ++row) {
			worldTransformBlocks_[row].push_back(nullptr);
			if (mapChipField_->GetMapChipTypeByIndex(column, row) != MapChipType::kBlock) {
				continue;
			}

			KamataEngine::WorldTransform* block = new KamataEngine::WorldTransform();
			block->Initialize();
			const ::Vector3 position = mapChipField_->GetMapChipPositionByIndex(column, row);
			block->translation_ = {position.x, position.y, position.z};
			block->scale_ = {MapChipField::kBlockWidth, MapChipField::kBlockHeight, MapChipField::kBlockWidth};
			worldTransformBlocks_[row][column] = block;
		}
	}
	generatedBlockColumnCount_ = targetColumnCount;
}

void GameScene::CheckAllCollisions() {

#pragma region 自キャラと敵キャラの当たり判定

	// 自キャラのAABBを取得
	AABB aabb1 = player_->GetAABB();

	// ボス弾とプレイヤーの判定。回避中は弾をすり抜ける。
	for (auto it = enemyBullets_.begin(); it != enemyBullets_.end();) {
		EnemyBullet* bullet = *it;
		if (!player_->IsDodging() && IsCollision(aabb1, bullet->GetAABB())) {
			player_->OnCollision(boss_);
			delete bullet;
			it = enemyBullets_.erase(it);
		} else {
			++it;
		}
	}

	// 自キャラと敵すべての当たり判定をループで処理
	for (Enemy* enemy : enemies_) {

		if (enemy->IsCollisionDisabled()) {
			continue;
		}

		// 敵のAABBを取得
		AABB aabb2 = enemy->GetAABB();

		// 回避中は敵との接触判定をしない（地形との判定はPlayer側で継続）。
		if (player_->IsDodging()) {
			continue;
		}

		// 回転攻撃はプレイヤー中心の球形範囲で命中を判定する。
		if (player_->IsSpinAttacking() && player_->IsSpinAttackHit(aabb2)) {
			PlayHammerHitSound();
			enemy->OnCollision(player_);
			hitStopFrames_ = 6;
			cameraController_->StartShake(30, 0.18f);
		} else if (IsCollision(aabb1, aabb2)) {
			player_->OnCollision(enemy);
		}
	}

	// 画面固定で管理しているボスも、プレイヤーとの接触を判定する。
	if (boss_ && !boss_->IsCollisionDisabled()) {
		const AABB bossAabb = boss_->GetAABB();
		const bool isBossTackling = (bossPhase_ == BossPhase::kPhaseTwo || bossPhase_ == BossPhase::kPhaseThree) &&
			bossTackleState_ == BossTackleState::kDashing;
		AABB bossContactAabb = bossAabb;
		if (isBossTackling && bossTacklePreviousAabbValid_) {
			// 高速移動でフレーム間にプレイヤーを通り越しても当たるよう、前後の範囲をつなぐ。
			bossContactAabb.min.x = (std::min)(bossTacklePreviousAabb_.min.x, bossAabb.min.x);
			bossContactAabb.min.y = (std::min)(bossTacklePreviousAabb_.min.y, bossAabb.min.y);
			bossContactAabb.min.z = (std::min)(bossTacklePreviousAabb_.min.z, bossAabb.min.z);
			bossContactAabb.max.x = (std::max)(bossTacklePreviousAabb_.max.x, bossAabb.max.x);
			bossContactAabb.max.y = (std::max)(bossTacklePreviousAabb_.max.y, bossAabb.max.y);
			bossContactAabb.max.z = (std::max)(bossTacklePreviousAabb_.max.z, bossAabb.max.z);
		}
		if (player_->IsSpinAttacking() && player_->IsSpinAttackHit(bossAabb)) {
			if (bossHp_ > 0 && !bossHitThisAttack_) {
				PlayHammerHitSound();
				--bossHp_;
				if (bossHp_ == kBossPhaseTwoHp && bossPhase_ == BossPhase::kPhaseOne) {
					bossPhase_ = BossPhase::kTransition;
					bossTransitionToPhaseThree_ = false;
					bossTransitionRoarStarted_ = false;
					bossPhaseTimer_ = 0.0f;
					bossTelegraphActive_ = false;
					boss_->SetScreenBossRoaring(false);
				} else if (bossHp_ == kBossPhaseThreeHp && bossPhase_ == BossPhase::kPhaseTwo) {
					bossPhase_ = BossPhase::kTransition;
					bossTransitionToPhaseThree_ = true;
					bossTransitionRoarStarted_ = false;
					bossPhaseTimer_ = 0.0f;
					bossTackleState_ = BossTackleState::kWaiting;
					bossTackleTimer_ = 0.0f;
					bossTackleHitPlayer_ = false;
					bossTacklePreviousAabbValid_ = false;
					bossTelegraphActive_ = false;
					boss_->SetScreenBossRoaring(false);
				}
				bossHitThisAttack_ = true;
				const bool bossDefeated = bossHp_ == 0;
				CreateHitEffectAtContact(player_->GetWorldPosition(), bossAabb, bossDefeated);
				hitStopFrames_ = 6;
				cameraController_->StartShake(30, 0.35f);
				if (bossHp_ > 0) {
					boss_->StartHurtAnimation();
				} else {
					boss_->StartDeathAnimation();
				}
				cameraController_->PauseScroll();
				player_->StartBossHitKnockback();
			}
		} else if (((bossPhase_ != BossPhase::kPhaseTwo && bossPhase_ != BossPhase::kPhaseThree) ||
			(isBossTackling && !bossTackleHitPlayer_)) &&
			!player_->IsDodging() && IsCollision(aabb1, bossContactAabb) && !player_->IsKnockback()) {
			player_->OnCollision(boss_);
			if (isBossTackling) {
				bossTackleHitPlayer_ = true;
				cameraController_->StartShake(12, 0.16f);
			}
		}
		bossTacklePreviousAabb_ = bossAabb;
		bossTacklePreviousAabbValid_ = isBossTackling;
	}

	for (ShieldEnemy* shieldEnemy : shieldEnemies_) {
		// すでに死んでいる、またはコリジョン無効ならスキップ
		if (shieldEnemy->IsCollisionDisabled()) {
			continue;
		}

		// シールドエネミーのAABBを取得
		AABB aabb2 = shieldEnemy->GetAABB();

		if (player_->IsDodging()) {
			continue;
		}

		if (player_->IsSpinAttacking() && player_->IsSpinAttackHit(aabb2)) {
			PlayHammerHitSound();
			shieldEnemy->OnCollision(player_);
			hitStopFrames_ = 6;
			cameraController_->StartShake(30, 0.25f);
		} else if (IsCollision(aabb1, aabb2)) {
			player_->OnCollision(shieldEnemy);
			shieldEnemy->OnCollision(player_);
		}
	}

#pragma endregion
}

void GameScene::ChangePhase() {
	switch (phase_) {
	case Phase::kPlay:
		// プレイフェーズの初期化
		break;

	case Phase::kDeath:
		if (deathParticles_) {
			deathParticles_->Update();
		}

		//パーティクルが終了したら、ゲームシーン全体の終了フラグを立てる
		if (deathParticles_ && deathParticles_->IsFinished()) {
			finished_ = true;
		}
		break;
	}
}

void GameScene::InitializeForestBackground() {
	forestBackgroundBlocks_.clear();
	const auto addBlock = [this](float x, float y, float width, float height, float parallax, float worldZ, const Vector4& tint) {
		auto block = std::make_unique<ForestBackgroundBlock>();
		block->worldTransform.Initialize();
		block->objectColor.Initialize();
		block->objectColor.SetColor(tint);
		block->layoutX = x;
		block->layoutY = y;
		block->layoutWidth = width;
		block->layoutHeight = height;
		block->parallax = parallax;
		block->worldZ = worldZ;
		forestBackgroundBlocks_.push_back(std::move(block));
	};
	const auto addGroundBlock = [this, &addBlock](float x, float y, float width, float height, float parallax, float worldZ, const Vector4& tint) {
		addBlock(x, y, width, height, parallax, worldZ, tint);
		forestBackgroundBlocks_.back()->isGroundTile = true;
	};
	const auto addCenteredBlock = [&addBlock](float centerX, float centerY, float width, float height, float parallax, float worldZ, const Vector4& tint) {
		addBlock(centerX - width * 0.5f, centerY - height * 0.5f, width, height, parallax, worldZ, tint);
	};
	const auto addTree = [this](float centerX, float groundY, float width, float height, float parallax, float worldZ, const Vector4& tint) {
		auto tree = std::make_unique<ForestBackgroundBlock>();
		tree->worldTransform.Initialize();
		tree->objectColor.Initialize();
		tree->objectColor.SetColor(tint);
		tree->layoutX = centerX - width * 0.5f;
		tree->layoutY = groundY - height;
		tree->layoutWidth = width;
		tree->layoutHeight = height;
		tree->parallax = parallax;
		tree->worldZ = worldZ;
		tree->usesTreeModel = true;
		forestBackgroundBlocks_.push_back(std::move(tree));
	};
	const auto addGrass = [this](float centerX, float groundY, float width, float height, float parallax, float worldZ, const Vector4& tint) {
		auto grass = std::make_unique<ForestBackgroundBlock>();
		grass->worldTransform.Initialize();
		grass->objectColor.Initialize();
		grass->objectColor.SetColor(tint);
		grass->layoutX = centerX - width * 0.5f;
		grass->layoutY = groundY - height;
		grass->layoutWidth = width;
		grass->layoutHeight = height;
		grass->parallax = parallax;
		grass->worldZ = worldZ;
		grass->usesGrassModel = true;
		forestBackgroundBlocks_.push_back(std::move(grass));
	};

	// OBJ内の材質色に奥行きごとの色味を重ね、空気遠近法を表現する。
	// 高さの違う地面レイヤー間から空が見えないよう、最背面に連続した下地を敷く。
	addGroundBlock(-640.0f, 560.0f, 2560.0f, 160.0f, 0.0f, 68.0f, Vector4{0.34f, 0.58f, 0.30f, 1.0f});
	forestBackgroundBlocks_.back()->isBackgroundGround = true;
	// 既存の背景地面。位置・高さ・サイズはそのまま維持する。
	addGroundBlock(-640.0f, 620.0f, 2560.0f, 100.0f, 0.0f, 67.0f, Vector4{0.34f, 0.58f, 0.30f, 1.0f});
	forestBackgroundBlocks_.back()->isBackgroundGround = true;

	const Vector4 farTint{1.10f, 1.10f, 1.06f, 1.0f};
	const Vector4 midTint{0.90f, 1.00f, 0.88f, 1.0f};
	const Vector4 nearTint{0.78f, 0.92f, 0.76f, 1.0f};
	const Vector4 farSoil{0.28f, 0.35f, 0.23f, 1.0f};
	const Vector4 farGrass{0.43f, 0.61f, 0.34f, 1.0f};
	const Vector4 midSoil{0.22f, 0.29f, 0.17f, 1.0f};
	const Vector4 midGrass{0.29f, 0.48f, 0.22f, 1.0f};
	const Vector4 nearSoil{0.18f, 0.24f, 0.13f, 1.0f};
	const Vector4 nearGrass{0.21f, 0.39f, 0.16f, 1.0f};

	// 遠景・中景・近景にOBJの木を配置。木同士が重なりにくい間隔を取る。
	for (float x : {120.0f, 640.0f, 1140.0f}) {
		addTree(x, 615.0f, 170.0f, 230.0f, 0.12f, 65.0f, farTint);
	}
	for (float x : {180.0f, 650.0f, 1120.0f}) {
		addTree(x, 655.0f, 210.0f, 275.0f, 0.28f, 40.0f, midTint);
	}
	for (float x : {320.0f, 960.0f}) {
		addTree(x, 695.0f, 250.0f, 310.0f, 0.48f, 18.0f, nearTint);
	}
	// 草もOBJモデルに置き換え、地面に沿って間隔を空けて配置する。
	for (float x : {100.0f, 400.0f, 700.0f, 1000.0f}) {
		addGrass(x, 695.0f, 82.0f, 92.0f, 0.48f, 17.5f, nearTint);
	}
	for (float x : {260.0f, 820.0f}) {
		addGrass(x, 655.0f, 58.0f, 70.0f, 0.28f, 39.5f, midTint);
	}
	// 木の根元が浮いて見えないよう、各奥行きの木の下に土と草地を敷く。
	addGroundBlock(0.0f, 625.0f, 1280.0f, 95.0f, 0.12f, 65.8f, farSoil);
	addGroundBlock(0.0f, 615.0f, 1280.0f, 10.0f, 0.12f, 65.8f, farGrass);
	addGroundBlock(0.0f, 665.0f, 1280.0f, 55.0f, 0.28f, 40.8f, midSoil);
	addGroundBlock(0.0f, 655.0f, 1280.0f, 10.0f, 0.28f, 40.8f, midGrass);
	addGroundBlock(0.0f, 705.0f, 1280.0f, 15.0f, 0.48f, 18.8f, nearSoil);
	addGroundBlock(0.0f, 695.0f, 1280.0f, 10.0f, 0.48f, 18.8f, nearGrass);
	// ここで画面用の配置図をワールド座標へ一度だけ変換する。
	// 以降の描画ではカメラに合わせてY/Zや大きさを貼り直さず、立体物として扱う。
	const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	const float projectionScaleX = camera_.matProjection.m[0][0];
	const float projectionScaleY = camera_.matProjection.m[1][1];
	if (screenWidth <= 0.0f || screenHeight <= 0.0f || projectionScaleX <= 0.0f || projectionScaleY <= 0.0f) {
		return;
	}
	forestBackgroundOriginCameraX_ = camera_.translation_.x;
	for (const auto& block : forestBackgroundBlocks_) {
		const float depth = block->worldZ - camera_.translation_.z;
		if (depth <= 0.001f) {
			continue;
		}
		const float pixelsPerUnitX = screenWidth * projectionScaleX / (2.0f * depth);
		const float pixelsPerUnitY = screenHeight * projectionScaleY / (2.0f * depth);
		WorldTransform& transform = block->worldTransform;
		transform.translation_.x = camera_.translation_.x + (block->layoutX + block->layoutWidth * 0.5f - 640.0f) / pixelsPerUnitX;
		transform.translation_.y = camera_.translation_.y + (360.0f - block->layoutY - block->layoutHeight * 0.5f) / pixelsPerUnitY;
		transform.translation_.z = block->worldZ;
		transform.scale_ = {block->layoutWidth / pixelsPerUnitX, block->layoutHeight / pixelsPerUnitY, 0.0f};
		// 幅に応じた奥行きを持たせ、Y軸にも傾けてブロックの側面を見せる。
		transform.scale_.z = block->isBackgroundGround ? 0.002f : (std::max)(transform.scale_.x * (block->usesTreeModel ? 0.65f : (block->usesGrassModel ? 0.28f : 0.35f)), 0.35f);
		transform.rotation_ = {0.0f, 0.0f, 0.0f};
		block->baseWorldX = transform.translation_.x;
		block->tileWorldWidth = 1280.0f / pixelsPerUnitX;
		transform.matWorld_ = MakeAffineMatrix(transform.scale_, transform.rotation_, transform.translation_);
		transform.TransferMatrix();
	}
}

void GameScene::DrawForestBackground() {
	if (!modelMap_ || !modelBlock_) {
		return;
	}
	const float cameraDeltaX = camera_.translation_.x - forestBackgroundOriginCameraX_;
	for (const auto& block : forestBackgroundBlocks_) {
		const float period = block->tileWorldWidth;
		if (period <= 0.001f) {
			continue;
		}
		// カメラ移動の一部だけ背景に反映し、奥の木ほどゆっくり流す。
		const float unwrappedWorldX = block->baseWorldX + cameraDeltaX * (1.0f - block->parallax);
		const int centerTile = static_cast<int>(std::floor((camera_.translation_.x - unwrappedWorldX) / period));
		for (int tile = centerTile - 2; tile <= centerTile + 2; ++tile) {
			WorldTransform& transform = block->worldTransform;
			transform.translation_.x = unwrappedWorldX + static_cast<float>(tile) * period;
			// 地面は画面内に残っている間描画し、木や草は従来の余白設定でカリングする。
			const float halfBlockWidth = transform.scale_.x * 0.5f;
			const float cullMargin = block->isGroundTile ? 0.0f : period * -0.05f;
			if (transform.translation_.x + halfBlockWidth < camera_.translation_.x - period * 0.5f - cullMargin ||
				transform.translation_.x - halfBlockWidth > camera_.translation_.x + period * 0.5f + cullMargin) {
				continue;
			}
			transform.matWorld_ = MakeAffineMatrix(transform.scale_, transform.rotation_, transform.translation_);
			transform.TransferMatrix();
			if (block->usesTreeModel && modelForestTree_) {
				modelForestTree_->Draw(transform, camera_, &block->objectColor);
			} else if (block->usesGrassModel && modelForestGrass_) {
				modelForestGrass_->Draw(transform, camera_, &block->objectColor);
			} else {
				modelBlock_->Draw(transform, camera_, textureHandleWhite_, &block->objectColor);
			}
		}
	}
}

void GameScene::DrawSummonMagicCircles() {
	if (summonMagicCircles_.empty() || !modelSummonMagicCircle_) {
		return;
	}
	for (const std::unique_ptr<SummonMagicCircle>& circle : summonMagicCircles_) {
		modelSummonMagicCircle_->Draw(circle->worldTransform, camera_, &circle->objectColor);
	}
}

void GameScene::UpdateBossAttack() {
	constexpr float kPhaseOneShotInterval = 1.8f;
	constexpr float kPhaseTwoShotInterval = 2.8f;
	constexpr float kTelegraphDuration = 0.5f;
	constexpr float kBulletSpeed = 0.55f;
	if (!boss_ || bossHp_ <= 0 || boss_->IsDead()) {
		bossTelegraphActive_ = false;
		return;
	}
	if (bossPhase_ == BossPhase::kTransition) {
		bossTelegraphActive_ = false;
		return;
	}
	// タックル中は弾を重ねず、待機状態に戻ったら弾攻撃を再開する。
	if ((bossPhase_ == BossPhase::kPhaseTwo || bossPhase_ == BossPhase::kPhaseThree) &&
		bossTackleState_ != BossTackleState::kWaiting) {
		bossTelegraphActive_ = false;
		return;
	}
	const float shotInterval = (bossPhase_ == BossPhase::kPhaseTwo || bossPhase_ == BossPhase::kPhaseThree)
		? kPhaseTwoShotInterval : kPhaseOneShotInterval;

	bossShotTimer_ += 1.0f / 60.0f;
	if (bossShotTimer_ >= shotInterval - kTelegraphDuration && !bossTelegraphActive_) {
		// 予告線を出し始めた時点のプレイヤー位置を狙いとして固定する。
		Vector3 muzzlePosition = boss_->GetWorldPosition();
		muzzlePosition.x = boss_->GetAABB().min.x - 0.8f;
		const Vector3 target = player_->GetWorldPosition();
		const float dx = target.x - muzzlePosition.x;
		const float dy = target.y - muzzlePosition.y;
		const float dz = target.z - muzzlePosition.z;
		bossAttackLineLength_ = std::sqrt(dx * dx + dy * dy + dz * dz);
		if (bossAttackLineLength_ > 0.001f) {
			bossAttackDirection_ = {dx / bossAttackLineLength_, dy / bossAttackLineLength_, dz / bossAttackLineLength_};
		} else {
			bossAttackDirection_ = {-1.0f, 0.0f, 0.0f};
			bossAttackLineLength_ = 1.0f;
		}
		bossTelegraphActive_ = true;
		PlayBossWarningSound();
	}
	if (bossShotTimer_ < shotInterval) {
		return;
	}
	bossShotTimer_ = 0.0f;
	bossTelegraphActive_ = false;

	// 予告線と同じ方向へ直線弾を撃つ。
	Vector3 origin = boss_->GetWorldPosition();
	origin.x = boss_->GetAABB().min.x - 0.8f;
	const Vector3 velocity{bossAttackDirection_.x * kBulletSpeed, bossAttackDirection_.y * kBulletSpeed, bossAttackDirection_.z * kBulletSpeed};
	EnemyBullet* bullet = new EnemyBullet();
	bullet->Initialize(modelBossBullet_, &camera_, mapChipField_, origin, velocity);
	enemyBullets_.push_back(bullet);
}

void GameScene::UpdateBossPhase() {
	constexpr float kDeltaTime = 1.0f / 60.0f;
	constexpr float kTransitionDuration = 1.2f;
	constexpr float kSummonInterval = 7.0f;
	constexpr float kSummonRoarDuration = 0.8f;
	constexpr float kWaitBeforeTackle = 4.0f;
	constexpr float kTackleTelegraphDuration = 1.0f;
	constexpr float kTackleDashDuration = 1.0f;
	constexpr float kTackleReturnDuration = 0.9f;
	constexpr float kBossScreenX = 0.78f;
	constexpr float kBossScreenY = -0.5f;
	constexpr float kTackleExitScreenX = -1.2f;
	constexpr float kTackleReturnScreenX = 1.15f;
	constexpr float kTackleReturnScreenY = 1.15f;

	if (bossPhase_ == BossPhase::kTransition) {
		bossPhaseTimer_ += kDeltaTime;
		if (!bossTransitionRoarStarted_ && bossPhaseTimer_ >= kBossPhaseBarRefillDuration) {
			bossTransitionRoarStarted_ = true;
			bossPhaseTimer_ = 0.0f;
			boss_->SetScreenBossRoaring(true);
			PlayBossRoarSound();
			cameraController_->StartShake(bossTransitionToPhaseThree_ ? 120 : 72, 0.34f);
		 return;
		}
		const float roarDuration = bossTransitionToPhaseThree_ ? 2.0f : kTransitionDuration;
		if (bossTransitionRoarStarted_ && bossPhaseTimer_ >= roarDuration) {
			boss_->SetScreenBossRoaring(false);
			bossPhase_ = bossTransitionToPhaseThree_ ? BossPhase::kPhaseThree : BossPhase::kPhaseTwo;
			bossTransitionRoarStarted_ = false;
			bossTackleState_ = BossTackleState::kWaiting;
			bossTackleTimer_ = 0.0f;
			bossShotTimer_ = 0.0f;
			bossPhaseTimer_ = 0.0f;
			if (bossTransitionToPhaseThree_) {
				bossTransitionToPhaseThree_ = false;
				bossSummonTimer_ = 0.0f;
				bossSummonRoarTimer_ = 0.0f;
				// 咆哮の後に召喚し、フェーズ移行を見せる。
				PlayBossSummonSound();
				SummonNormalEnemy(0.78f);
				SummonNormalEnemy(0.98f);
			}
		}
		return;
	}

	if (!boss_ || bossHp_ <= 0 || boss_->IsDead()) {
		return;
	}

	if (bossPhase_ == BossPhase::kPhaseThree) {
		if (bossSummonRoarTimer_ > 0.0f) {
			bossSummonRoarTimer_ -= kDeltaTime;
			if (bossSummonRoarTimer_ <= 0.0f) {
				bossSummonRoarTimer_ = 0.0f;
				boss_->SetScreenBossRoaring(false);
			}
		}

		bossSummonTimer_ += kDeltaTime;
		if (bossSummonTimer_ >= kSummonInterval) {
			bossSummonTimer_ = 0.0f;
			size_t aliveEnemyCount = 0;
			for (Enemy* enemy : enemies_) {
				if (enemy && !enemy->IsDead()) {
					++aliveEnemyCount;
				}
			}
			constexpr size_t kMaxActiveEnemies = 6;
			if (aliveEnemyCount < kMaxActiveEnemies) {
				bossSummonRoarTimer_ = kSummonRoarDuration;
				boss_->SetScreenBossRoaring(true);
				PlayBossSummonSound();
				SummonNormalEnemy(0.96f);
			}
		}
	}

	// フェーズ3では召喚に加え、フェーズ2までの弾とタックルも続ける。
	if (bossPhase_ != BossPhase::kPhaseTwo && bossPhase_ != BossPhase::kPhaseThree) {
		return;
	}

	bossTackleTimer_ += kDeltaTime;
	switch (bossTackleState_) {
	case BossTackleState::kWaiting:
		boss_->SetScreenBossPosition(kBossScreenX, kBossScreenY);
		if (bossTackleTimer_ >= kWaitBeforeTackle) {
			bossTackleTimer_ = 0.0f;
			bossTackleState_ = BossTackleState::kTelegraph;
			PlayBossWarningSound();
			bossTelegraphActive_ = false;
			bossShotTimer_ = 0.0f;
			bossTackleHitPlayer_ = false;
			boss_->SetScreenBossRoaring(true);

			// プレイヤーの位置に関係なく、画面下部の固定高さを通過する。
			constexpr float kTackleTargetScreenY = -0.8f;
			bossTackleTargetX_ = kTackleExitScreenX;
			bossTackleTargetY_ = kTackleTargetScreenY;
		}
		break;

	case BossTackleState::kTelegraph:
		boss_->SetScreenBossPosition(kBossScreenX, kBossScreenY);
		boss_->SetScreenBossRoaring(true);
		if (bossTackleTimer_ >= kTackleTelegraphDuration) {
			bossTackleTimer_ = 0.0f;
			bossTackleState_ = BossTackleState::kDashing;
			bossTelegraphActive_ = false;
			boss_->SetScreenBossRoaring(false);
			bossTackleStartX_ = kBossScreenX;
			bossTackleStartY_ = kBossScreenY;
			cameraController_->StartShake(10, 0.12f);
		}
		break;

	case BossTackleState::kDashing: {
		const float t = (std::clamp)(bossTackleTimer_ / kTackleDashDuration, 0.0f, 1.0f);
		const float easedT = t * t * (3.0f - 2.0f * t);
		boss_->SetScreenBossPosition(
			bossTackleStartX_ + (bossTackleTargetX_ - bossTackleStartX_) * easedT,
			bossTackleStartY_ + (bossTackleTargetY_ - bossTackleStartY_) * easedT);
		if (t >= 1.0f) {
			bossTackleTimer_ = 0.0f;
			bossTackleState_ = BossTackleState::kReturning;
			// 左の画面外まで抜けた後、右上の画面外から定位置へ戻る。
			bossTackleStartX_ = kTackleReturnScreenX;
			bossTackleStartY_ = kTackleReturnScreenY;
			boss_->SetScreenBossPosition(bossTackleStartX_, bossTackleStartY_);
		}
		break;
	}

	case BossTackleState::kReturning: {
		const float t = (std::clamp)(bossTackleTimer_ / kTackleReturnDuration, 0.0f, 1.0f);
		const float easedT = t * t * (3.0f - 2.0f * t);
		boss_->SetScreenBossPosition(
			bossTackleStartX_ + (kBossScreenX - bossTackleStartX_) * easedT,
			bossTackleStartY_ + (kBossScreenY - bossTackleStartY_) * easedT);
		if (t >= 1.0f) {
			bossTackleTimer_ = 0.0f;
			bossTackleState_ = BossTackleState::kWaiting;
		}
		break;
	}
	}
}

void GameScene::DrawBossAttackTelegraph() {
	if (!bossTelegraphActive_ || !boss_) {
		return;
	}

	Vector3 startWorld = boss_->GetWorldPosition();
	startWorld.x = boss_->GetAABB().min.x - 0.8f;
	Vector3 endWorld{
		startWorld.x + bossAttackDirection_.x * bossAttackLineLength_,
		startWorld.y + bossAttackDirection_.y * bossAttackLineLength_,
		startWorld.z + bossAttackDirection_.z * bossAttackLineLength_};
	// 線を少しカメラ側へ出し、ボスや地形に埋もれにくくする。
	startWorld.z -= 0.08f;
	endWorld.z -= 0.08f;
	const float dx = endWorld.x - startWorld.x;
	const float dy = endWorld.y - startWorld.y;
	const float screenPlaneLength = std::sqrt(dx * dx + dy * dy);
	if (screenPlaneLength <= 0.001f) {
		return;
	}
	const float perpendicularX = -dy / screenPlaneLength;
	const float perpendicularY = dx / screenPlaneLength;
	// 半透明の外側線と濃い中心線を重ねる。
	const float blinkTime = bossShotTimer_;
	const float blink = 0.5f + 0.5f * std::sin(blinkTime * 28.0f);
	const float glowAlpha = 0.14f + blink * 0.08f;
	const float lineAlpha = 0.48f + blink * 0.22f;
	PrimitiveDrawer* drawer = PrimitiveDrawer::GetInstance();
	for (int offsetIndex = -2; offsetIndex <= 2; ++offsetIndex) {
		const float offset = static_cast<float>(offsetIndex) * 0.05f;
		const Vector3 offsetStart{startWorld.x + perpendicularX * offset, startWorld.y + perpendicularY * offset, startWorld.z};
		const Vector3 offsetEnd{endWorld.x + perpendicularX * offset, endWorld.y + perpendicularY * offset, endWorld.z};
		const float alpha = offsetIndex == 0 ? lineAlpha : glowAlpha;
		drawer->DrawLine3d(offsetStart, offsetEnd, {1.0f, 0.08f, 0.08f, alpha});
	}
}

void GameScene::DrawBossTackleTelegraph() {
	if (!bossTackleWarningSprite_ || !boss_ ||
		(bossPhase_ != BossPhase::kPhaseTwo && bossPhase_ != BossPhase::kPhaseThree) ||
		bossTackleState_ != BossTackleState::kTelegraph) {
		return;
	}
	const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	if (screenWidth <= 0.0f || screenHeight <= 0.0f) {
		return;
	}
	// プレイヤーの高さを中心に、画面いっぱいの半透明な危険レーンをSprite 1枚で表示する。
	const float centerY = (1.0f - bossTackleTargetY_) * 0.5f * screenHeight;
	// ボス本体の高さも危険範囲に含め、見た目が赤い帯からはみ出さないようにする。
	constexpr float kHazardHalfHeightPixels = 100.0f;
	const float blink = 0.5f + 0.5f * std::sin(bossTackleTimer_ * 18.0f);
	bossTackleWarningSprite_->SetPosition({0.0f, centerY - kHazardHalfHeightPixels});
	bossTackleWarningSprite_->SetSize({screenWidth, kHazardHalfHeightPixels * 2.0f});
	bossTackleWarningSprite_->SetColor({1.0f, 0.02f, 0.02f, 0.16f + blink * 0.08f});
	Sprite::PreDraw();
	bossTackleWarningSprite_->Draw();
	Sprite::PostDraw();
}

void GameScene::UpdateEnemyBullets() {
	for (auto it = enemyBullets_.begin(); it != enemyBullets_.end();) {
		if ((*it)->Update()) {
			delete *it;
			it = enemyBullets_.erase(it);
		} else {
			++it;
		}
	}
}

void GameScene::CreateHitEffect(const KamataEngine::Vector3& position, bool isBossDefeat) {
	// 1. HitEffectの静的Create関数を呼び出して、新しいエフェクトを1個作る
	HitEffect* newHitEffect = HitEffect::Create(position, isBossDefeat);

	// 2. 先ほど作った大きな箱（リスト）に登録して、GameSceneに管理してもらう
	hitEffects_.push_back(newHitEffect);
}

void GameScene::DrawBossIntroConcentrationLines() {
	if (!boss_) {
		return;
	}
	const float screenWidth = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferWidth());
	const float screenHeight = static_cast<float>(DirectXCommon::GetInstance()->GetBackBufferHeight());
	const Vector3 bossPosition = boss_->GetWorldPosition();
	const float planeZ = bossPosition.z - 0.12f;
	const float depth = planeZ - camera_.translation_.z;
	const float projectionScaleX = camera_.matProjection.m[0][0];
	const float projectionScaleY = camera_.matProjection.m[1][1];
	if (screenWidth <= 0.0f || screenHeight <= 0.0f || depth <= 0.001f || projectionScaleX <= 0.0f || projectionScaleY <= 0.0f) {
		return;
	}
	auto screenToWorld = [&](float screenX, float screenY) {
		const float ndcX = screenX * 2.0f / screenWidth - 1.0f;
		const float ndcY = 1.0f - screenY * 2.0f / screenHeight;
		return Vector3{
			camera_.translation_.x + ndcX * depth / projectionScaleX,
			camera_.translation_.y + ndcY * depth / projectionScaleY,
			planeZ};
	};
	const float bossNdcX = (bossPosition.x - camera_.translation_.x) * projectionScaleX / depth;
	const float bossNdcY = (bossPosition.y - camera_.translation_.y) * projectionScaleY / depth;
	const float centerX = (bossNdcX + 1.0f) * 0.5f * screenWidth;
	const float centerY = (1.0f - bossNdcY) * 0.5f * screenHeight;
	constexpr int kRayCount = 112;
	constexpr int kStreakCount = 64;
	const float maxRadius = std::sqrt(screenWidth * screenWidth + screenHeight * screenHeight);
	const float time = bossIntroTimer_;
	const float rotation = time * 0.12f;
	const float pulse = 0.5f + 0.5f * std::sin(time * 18.0f);
	PrimitiveDrawer* drawer = PrimitiveDrawer::GetInstance();

	for (int i = 0; i < kRayCount; ++i) {
		const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / kRayCount + rotation;
		const float innerRadius = 95.0f + static_cast<float>((i * 47) % 105);
		const float rayPulse = 0.88f + 0.12f * std::sin(time * 13.0f + static_cast<float>(i) * 0.73f);
		const float outerRadius = maxRadius * (0.82f + static_cast<float>((i * 29) % 18) / 100.0f) * rayPulse;
		const float startX = centerX + std::cos(angle) * innerRadius;
		const float startY = centerY + std::sin(angle) * innerRadius;
		const float endX = centerX + std::cos(angle) * outerRadius;
		const float endY = centerY + std::sin(angle) * outerRadius;
		const float alpha = ((185.0f + 55.0f * (0.5f + 0.5f * std::sin(time * 16.0f + static_cast<float>(i)))) / 255.0f) * (0.9f + 0.1f * pulse);
		const Vector4 color = (i % 5 == 0) ? Vector4{1.0f, 1.0f, 1.0f, alpha} : Vector4{0.03f, 0.03f, 0.05f, alpha};
		drawer->DrawLine3d(screenToWorld(startX, startY), screenToWorld(endX, endY), color);
	}

	// 短い線を中心の外側から画面端へ流し、集中線に速度感を加える。
	for (int i = 0; i < kStreakCount; ++i) {
		const float phase = std::fmod(time * 1.35f + static_cast<float>(i) / kStreakCount, 1.0f);
		const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / kStreakCount + rotation * 0.55f;
		const float startRadius = 125.0f + phase * (maxRadius * 0.62f);
		const float streakLength = 22.0f + 48.0f * (0.5f + 0.5f * std::sin(time * 20.0f + static_cast<float>(i) * 1.7f));
		const float endRadius = startRadius + streakLength;
		const float startX = centerX + std::cos(angle) * startRadius;
		const float startY = centerY + std::sin(angle) * startRadius;
		const float endX = centerX + std::cos(angle) * endRadius;
		const float endY = centerY + std::sin(angle) * endRadius;
		const float fade = phase < 1.0f ? 1.0f - phase : 0.0f;
		const float alpha = fade * (i % 4 == 0 ? 0.82f : 0.68f);
		const Vector4 color = (i % 4 == 0) ? Vector4{1.0f, 1.0f, 1.0f, alpha} : Vector4{0.05f, 0.05f, 0.06f, alpha};
		drawer->DrawLine3d(screenToWorld(startX, startY), screenToWorld(endX, endY), color);
	}
}

void GameScene::CreateHitEffectAtContact(const KamataEngine::Vector3& attackCenter, const AABB& targetAabb, bool isBossDefeat) {
	// 攻撃中心に最も近い、敵の当たり判定表面をヒット位置として使う。
	const Vector3 hitPosition{
		std::clamp(attackCenter.x, targetAabb.min.x, targetAabb.max.x),
		std::clamp(attackCenter.y, targetAabb.min.y, targetAabb.max.y),
		std::clamp(attackCenter.z, targetAabb.min.z, targetAabb.max.z),
	};
	CreateHitEffect(hitPosition, isBossDefeat);
}

void GameScene::CreateGuardEffect(const KamataEngine::Vector3& position) {
	// 1. GuardEffectの静的Create関数を呼び出して、新しいエフェクトを1個作る
	GuardEffect* newGuardEffect = GuardEffect::Create(position);

	// 2. 先ほど作った大きな箱（リスト）に登録して、GameSceneに管理してもらう
	guardEffects_.push_back(newGuardEffect);
}

void GameScene::GenerateEnemyFromMapChip(uint8_t subID, uint32_t xIndex, uint32_t yIndex) {
	// マップチップのインデックスから、出現させるワールド座標を計算
	Vector3 pos = mapChipField_->GetMapChipPositionByIndex(xIndex, yIndex);

	switch (subID) {
	case 0: { //  通常の歩行敵
		Enemy* newEnemy = new Enemy();
		newEnemy->Initialize(enemyModel_, &camera_, pos);
		newEnemy->SetGameScene(this);
		enemies_.push_back(newEnemy);
		break;
	}
	case 1: { // シールドエネミー（盾敵）
		ShieldEnemy* newShieldEnemy = new ShieldEnemy();
		newShieldEnemy->Initialize(shieldEnemyModel_, &camera_, pos);
		newShieldEnemy->SetGameScene(this);
		shieldEnemies_.push_back(newShieldEnemy);
		break;
	}
	default:
		break;
	}
}

void GameScene::SummonNormalEnemy(float screenX) {
	// 召喚スライム専用サイズ。ここを変更しても通常敵とボスには影響しない。
	constexpr float kSummonedSlimeScale = 5.0f;
	constexpr float kSlimeModelBottomOffset = 0.333f;
	if (!player_ || !summonedEnemyModel_) {
		return;
	}

	Vector3 spawnPosition = player_->GetWorldPosition();
	const float viewDepth = spawnPosition.z - camera_.translation_.z;
	const float projectionScaleX = camera_.matProjection.m[0][0];
	if (viewDepth > 0.0f && projectionScaleX > 0.0f) {
		// カメラ右端付近に出し、通常敵の歩行速度でプレイヤー側へ向かわせる。
		spawnPosition.x = camera_.translation_.x + screenX * viewDepth / projectionScaleX;
	} else {
		spawnPosition.x += 24.0f;
	}
	if (mapChipField_) {
		const MapChipField::IndexSet index = mapChipField_->GetMapChipIndexSetByPosition(spawnPosition);
		float groundTop = 0.0f;
		bool foundGround = false;
		for (uint32_t yIndex = 0; yIndex < MapChipField::kNumBlockVertical; ++yIndex) {
			if (mapChipField_->GetMapChipTypeByIndex(index.xIndex, yIndex) != kBlock) {
				continue;
			}
			const MapChipField::Rect blockRect = mapChipField_->GetRectByIndex(index.xIndex, yIndex);
			if (blockRect.top <= spawnPosition.y + MapChipField::kBlockHeight &&
				(!foundGround || blockRect.top > groundTop)) {
				groundTop = blockRect.top;
				foundGround = true;
			}
		}
		if (foundGround) {
			// スライムOBJの下端が地面に接する位置に中心を置く。
			spawnPosition.y = groundTop + kSlimeModelBottomOffset * kSummonedSlimeScale;
		}
	}
	if (modelSummonMagicCircle_) {
		Vector3 circlePosition = spawnPosition;
		circlePosition.y = spawnPosition.y - kSlimeModelBottomOffset * kSummonedSlimeScale + 0.875f;
		circlePosition.z -= 0.12f;
		auto magicCircle = std::make_unique<SummonMagicCircle>();
		magicCircle->worldTransform.Initialize();
		magicCircle->worldTransform.translation_ = circlePosition;
		magicCircle->worldTransform.scale_ = {0.0f, 0.0f, 1.0f};
		magicCircle->objectColor.Initialize();
		magicCircle->objectColor.SetColor({1.0f, 1.0f, 1.0f, 1.0f});
		UpdateWorldTransform(magicCircle->worldTransform);
		summonMagicCircles_.push_back(std::move(magicCircle));
	}

	Enemy* summonedEnemy = new Enemy();
	summonedEnemy->Initialize(summonedEnemyModel_, &camera_, spawnPosition);
	summonedEnemy->SetScale(kSummonedSlimeScale);
	summonedEnemy->SetGameScene(this);
	summonedEnemy->SetGroundWalkingMapChipField(mapChipField_, kSlimeModelBottomOffset);
	enemies_.push_back(summonedEnemy);
	Vector3 summonParticlePosition = spawnPosition;
	summonParticlePosition.y -= kSlimeModelBottomOffset * kSummonedSlimeScale;
	hitEffects_.push_back(HitEffect::CreateSummon(summonParticlePosition));
}

