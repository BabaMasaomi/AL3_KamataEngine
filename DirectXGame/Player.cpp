#define NOMINMAX
#include "Player.h"
#include "MapChipField.h"
#include "Whip.h"
#include <cmath>
#include <algorithm>
#include <cassert>
#include <numbers>

// コンストラクタ&デストラクタ
Player::Player() {}
Player::~Player() {}

// KamataEngine::を毎回入力しなくてもいい様にする
using namespace KamataEngine;

/// <summary>
/// 自機の初期化関数
/// </summary>
/// <param name="model">3Dモデル</param>
/// <param name="camera">カメラ</param>
void Player::Initialize(Model* model, Model* modelAttack, Camera* camera, const Vector3 pos) {
	// ぬるぽチェック
	assert(model);

	// 引き数の内容をメンバ変数に記録
	camera_ = camera;

	// ワールドトランスフォームの初期化
	worldTransform_.Initialize();
	worldTransformAttack_.Initialize();

	// メンバ変数への代入処理

	// ステージの固定位置
	fixedY_ = pos.y;

	// プレイヤーの拡縮,回転,平行移動情報
	worldTransform_.scale_ = {2, 2, 2};
	worldTransform_.translation_ = pos;
	worldTransform_.rotation_.y = std::numbers::pi_v<float> / 2.0f;

	worldTransformAttack_.scale_ = {2.0f, 2.0f, 2.0f};

	// 3Dモデルの生成
	model_ = model;
	modelAttack_ = modelAttack;
}

/// <summary>
/// 自機の更新
/// </summary>
void Player::Update() {
	// 振る舞いを変更する
	if (behaiviorRequest_ != Behavior::kUnKnown) {
		behaivior_ = behaiviorRequest_;
		// 各振る舞いごとの初期化を実行
		switch (behaivior_) {
		case Behavior::kRoot:
			// 通常行動初期化
			BehaviorRootInitialize();
			break;

		case Behavior::kKnockBack:
			// ノックバック初期化
			BehaviorKnockBackInitialize();
			break;

		default:
			break;
		}
		// 振る舞いリクエストをリセット
		behaiviorRequest_ = Behavior::kUnKnown;
	}

	// Behaiviorの実行
	switch (behaivior_) {
	case Behavior::kRoot:
		// 通常行動更新
		BehaviorRootUpdate();
		break;

	case Behavior::kKnockBack:
		// ノックバック更新
		BehaviorKnockBackUpdate();
		break;

	default:
		break;
	}

	/*========== ②移動量を加味して衝突判定する ==========*/
	// 衝突情報を初期化
	CollisionMapInfo collisionMapInfo;
	// 移動量に速度の値をコピー
	collisionMapInfo.MovementAmount = velocity_;
	collisionMapInfo.MovementAmount.y = 0.0f;

	//// 画面外に出ない様に
	// bool isPushedByCamera = false;

	// float left = camera_->translation_.x - 21.0f;
	// float pushX = 0.0f;
	//// 画面漏れを対処
	// if (worldTransform_.translation_.x < left) {
	//	pushX = left - worldTransform_.translation_.x;
	//	isPushedByCamera = true;
	// }

	//// 圧死判定用に数値を管理
	// collisionMapInfo.MovementAmount.x += pushX;

	// マップ衝突チェック
	MapCollisionCheck(collisionMapInfo);

	/*========== ③判定結果を反映して移動 ==========*/
	MoveReflectingResult(collisionMapInfo);

	/*========== ⑤壁に接触している時の処理 ==========*/
	ContactWithWall(collisionMapInfo);

	// 攻撃エフェクトの位置更新
	if (isAttackEffect_) {
		worldTransformAttack_.translation_ = worldTransform_.translation_;
		worldTransformAttack_.rotation_ = worldTransform_.rotation_;
		transform_.worldMatrixUpdate(worldTransformAttack_);
	}

	/*========== ⑧行列計算 ==========*/
	// ワールド行列を計算し、行列を定数バッファに転送
	transform_.worldMatrixUpdate(worldTransform_);
}

// 通常行動初期化
void Player::BehaviorRootInitialize() {
	// 速度を初期化
	velocity_.x = 0.0f;
	velocity_.y = 0.0f;
	velocity_.z = 0.0f;
	// 回転角を初期化
	turnTimer_ = 0.0f;
	turnFirstRotationY_ = worldTransform_.rotation_.y;
}

/// <summary>
/// 通常行動更新
/// </summary>
void Player::BehaviorRootUpdate() {
	// 攻撃キーを押したら
	if (Input::GetInstance()->TriggerKey(DIK_Z)) {
		// Whipクラスに鞭攻撃の開始をリクエスト

	}

	/*========== ①移動入力 ==========*/

	// 左右移動入力
	if (Input::GetInstance()->PushKey(DIK_D) || Input::GetInstance()->PushKey(DIK_A) || Input::GetInstance()->PushKey(DIK_W) || Input::GetInstance()->PushKey(DIK_S)) {
		// 加速
		Vector3 acceleration = {};

		// 左右移動
		if (Input::GetInstance()->PushKey(DIK_D)) {
			// 速度と逆方向の時は急ブレーキ
			if (velocity_.x < 0.0f) {
				velocity_.x *= (1.0f - kAttenuation);
			}

			// 右移動
			acceleration.x += kAcceleration;

			// 体を右に
			if (lrDirection_ != LRDirection::kRight) {
				lrDirection_ = LRDirection::kRight;
				// 旋回開始時の角度を記録
				turnFirstRotationY_ = worldTransform_.rotation_.y;

				// 旋回タイマーをリセット
				turnTimer_ = kTimeTurn;
			}

		} else if (Input::GetInstance()->PushKey(DIK_A)) {
			// 速度と逆方向の時は急ブレーキ
			if (velocity_.x > 0.0f) {
				velocity_.x *= (1.0f - kAttenuation);
			}

			// 左移動
			acceleration.x -= kAcceleration;

			// 体を左に
			if (lrDirection_ != LRDirection::kLeft) {
				lrDirection_ = LRDirection::kLeft;
				// 旋回開始時の角度を記録
				turnFirstRotationY_ = worldTransform_.rotation_.y;

				// 旋回タイマーをリセット
				turnTimer_ = kTimeTurn;
			}
		}

		// 加速/減速
		velocity_.x += acceleration.x;

		// 最大速度制限
		velocity_.x = std::clamp(velocity_.x, -kLimitRunSpeed, kLimitRunSpeed);

		// 前後移動
		if (Input::GetInstance()->PushKey(DIK_W)) {
			// 速度と逆方向の時は急ブレーキ
			if (velocity_.z < 0.0f) {
				velocity_.z *= (1.0f - kAttenuation);
			}

			// 右移動
			acceleration.z += kAcceleration;

			// 体を右に
			if (lrDirection_ != LRDirection::kRight) {
				lrDirection_ = LRDirection::kRight;
				// 旋回開始時の角度を記録
				turnFirstRotationY_ = worldTransform_.rotation_.y;

				// 旋回タイマーをリセット
				turnTimer_ = kTimeTurn;
			}

		} else if (Input::GetInstance()->PushKey(DIK_S)) {
			// 速度と逆方向の時は急ブレーキ
			if (velocity_.z > 0.0f) {
				velocity_.z *= (1.0f - kAttenuation);
			}

			// 左移動
			acceleration.z -= kAcceleration;

			// 体を左に
			if (lrDirection_ != LRDirection::kLeft) {
				lrDirection_ = LRDirection::kLeft;
				// 旋回開始時の角度を記録
				turnFirstRotationY_ = worldTransform_.rotation_.y;

				// 旋回タイマーをリセット
				turnTimer_ = kTimeTurn;
			}
		}

		// 加速/減速
		velocity_.z += acceleration.z;

		// 最大速度制限
		velocity_.z = std::clamp(velocity_.z, -kLimitRunSpeed, kLimitRunSpeed);

	} else {
		// 入力していない時は減速
		velocity_.x *= (1.0f - kAttenuation);
		velocity_.z *= (1.0f - kAttenuation);
	}

	/*========== ⑦旋回制御 ==========*/
	if (turnTimer_ > 0.0f) {
		// 旋回タイマーを1/60秒だけカウントダウン
		turnTimer_ -= 1.0f / 60.0f;
		turnTimer_ = std::max(turnTimer_, 0.0f);

		// 補間係数t
		float t = 1.0f - (turnTimer_ / kTimeTurn);
		t = std::clamp(t, 0.0f, 1.0f);

		// EaseInOutの形にする
		float easeT = t * t * (3.0f - 2.0f * t);

		// 左右の自キャラ角度テーブル
		float destinationRotationYTable[] = {
		    std::numbers::pi_v<float> / 2.0f,
		    std::numbers::pi_v<float> * 3.0f / 2.0f,
		};

		// 状態に応じた角度を取得する
		float destinationRotationY = destinationRotationYTable[static_cast<uint32_t>(lrDirection_)];
		//	自キャラの角度を調整する
		// 旋回タイマーを使って角度を線形補間する
		worldTransform_.rotation_.y = turnFirstRotationY_ + (destinationRotationY - turnFirstRotationY_) * easeT;
	}
}

/// <summary>
/// ノックバック初期化
/// </summary>
void Player::BehaviorKnockBackInitialize() {
	// タイマー初期化
	knockBackTimer_ = 0.0f;
	// 速度初期化
	velocity_.x = 0.0f;
	velocity_.y = 0.0f;
	velocity_.z = 0.0f;
}

/// <summary>
/// ノックバック更新
/// </summary>
void Player::BehaviorKnockBackUpdate() {
	// 攻撃を終了させる
	EndAttack();
	// ノックバック時間を計測
	knockBackTimer_ += 1.0f / 60.0f;
	// ノックバック方向に移動
	velocity_.x = knockBackDirection_ * kKnockBackSpeed;
	// ノックバック時間が経過したら通常行動に戻す
	if (knockBackTimer_ >= kKnockBackTime) {
		behaiviorRequest_ = Behavior::kRoot;
	}
}

/// <summary>
/// 自機の描画
/// </summary>
void Player::Draw() {
	// 自機を描画
	model_->Draw(worldTransform_, *camera_);

	// 攻撃エフェクトを描画
	if (isAttackEffect_) {
		modelAttack_->Draw(worldTransformAttack_, *camera_);
	}
}

/// <summary>
/// マップ衝突判定
/// </summary>
/// <param name="info">マップとの当たり判定情報</param>
void Player::MapCollisionCheck(CollisionMapInfo& info) {
	// 方向別のマップ衝突判定
	MapCollisionCheckTop(info);    // 上方向
	MapCollisionCheckBottom(info); // 下方向
	MapCollisionCheckRight(info);  // 右方向
	MapCollisionCheckLeft(info);   // 左方向
}

/// <summary>
/// 指定した角の座標計算
/// </summary>
/// <param name="center">指定したい角の矩形の座標</param>
/// <param name="corner">指定した角</param>
Vector3 Player::CornerPosition(const Vector3& center, Corner corner) {
	Vector3 result = {};

	Vector3 offsetTable[kNumCorner] = {
	    {+kWidth / 2.0f, 0.0f, -kDepth / 2.0f}, // 右下
	    {-kWidth / 2.0f, 0.0f, -kDepth / 2.0f}, // 左下
	    {+kWidth / 2.0f, 0.0f, +kDepth / 2.0f}, // 右上
	    {-kWidth / 2.0f, 0.0f, +kDepth / 2.0f}  // 左上
	};

	result.x = center.x + offsetTable[static_cast<uint32_t>(corner)].x;
	result.y = center.y;
	result.z = center.z + offsetTable[static_cast<uint32_t>(corner)].z;

	return result;
}

// 方向別のマップ衝突判定
// 上方向
void Player::MapCollisionCheckTop(CollisionMapInfo& info) {
	// 上昇しているか
	if (info.MovementAmount.z <= 0.0f) {
		return;
	}

	// 移動後の中心座標
	const Vector3 nextCenter = {
	    worldTransform_.translation_.x + info.MovementAmount.x,
	    worldTransform_.translation_.y,
	    worldTransform_.translation_.z + info.MovementAmount.z,
	};

	Vector3 checkPositions[] = {
	    CornerPosition(nextCenter, kLeftTop),
	    CornerPosition(nextCenter, kRightTop),
	};

	// 横の壁との境界を拾わないよう、X方向に少し内側へ寄せる
	checkPositions[0].x += kMargin;
	checkPositions[1].x -= kMargin;

	// めり込みの解消に使用
	float resolvedMovementZ = info.MovementAmount.z;
	bool hitWall = false;

	for (const Vector3& position : checkPositions) {
		const auto index = mapChipField_->GetMapChipIndexSetByPosition(position);

		if (mapChipField_->GetMapChipTypeByIndex(index.xIndex, index.yIndex) != MapChipType::kBlock) {
			continue;
		}

		const auto rect = mapChipField_->GetRectByIndex(index.xIndex, index.yIndex);

		// プレイヤーの+Z端を、ブロックの-Z端の手前へ合わせる
		const float candidateMovementZ = rect.bottom - worldTransform_.translation_.z - (kDepth / 2.0f + kMargin);
		resolvedMovementZ = std::min(resolvedMovementZ, candidateMovementZ);

		hitWall = true;
	}

	if (hitWall) {
		info.MovementAmount.z = resolvedMovementZ;
		info.isWallCollideZ = true;
	}
}

// 下方向
void Player::MapCollisionCheckBottom(CollisionMapInfo& info) {
	// 降下しているか
	if (info.MovementAmount.z >= 0.0f) {
		return;
	}

	// 移動後の中心座標
	const Vector3 nextCenter = {
	    worldTransform_.translation_.x + info.MovementAmount.x,
	    worldTransform_.translation_.y,
	    worldTransform_.translation_.z + info.MovementAmount.z,
	};

	Vector3 checkPositions[] = {
	    CornerPosition(nextCenter, kLeftBottom),
	    CornerPosition(nextCenter, kRightBottom),
	};

	// 横の壁との境界を拾わないよう、X方向に少し内側へ寄せる
	checkPositions[0].x += kMargin;
	checkPositions[1].x -= kMargin;

	// めり込みの解消に使用
	float resolvedMovementZ = info.MovementAmount.z;
	bool hitWall = false;

	for (const Vector3& position : checkPositions) {
		const auto index = mapChipField_->GetMapChipIndexSetByPosition(position);

		if (mapChipField_->GetMapChipTypeByIndex(index.xIndex, index.yIndex) != MapChipType::kBlock) {
			continue;
		}

		const auto rect = mapChipField_->GetRectByIndex(index.xIndex, index.yIndex);

		// プレイヤーの-Z端を、ブロックの+Z端の手前へ合わせる
		const float candidateMovementZ = rect.top - worldTransform_.translation_.z + (kDepth / 2.0f + kMargin);
		resolvedMovementZ = std::max(resolvedMovementZ, candidateMovementZ);
		hitWall = true;
	}

	if (hitWall) {
		info.MovementAmount.z = resolvedMovementZ;
		info.isWallCollideZ = true;
	}
}

// 右方向
void Player::MapCollisionCheckRight(CollisionMapInfo& info) {
	if (info.MovementAmount.x <= 0.0f) {
		return;
	}

	// 移動後の中心座標
	Vector3 nextCenter = {
	    worldTransform_.translation_.x + info.MovementAmount.x,
	    worldTransform_.translation_.y + info.MovementAmount.y,
	    worldTransform_.translation_.z + info.MovementAmount.z,
	};

	// 既存の角座標計算を利用
	Vector3 checkPositions[] = {
	    CornerPosition(nextCenter, kRightTop),
	    CornerPosition(nextCenter, kRightBottom),
	};

	// 床・天井を横壁として拾いにくくする
	checkPositions[0].z -= kMargin;
	checkPositions[1].z += kMargin;

	float resolvedMovementX = info.MovementAmount.x;
	bool hitWall = false;

	for (const Vector3& position : checkPositions) {
		MapChipField::IndexSet index = mapChipField_->GetMapChipIndexSetByPosition(position);

		// 隣のブロックではなく、接触したブロックだけを確認
		if (mapChipField_->GetMapChipTypeByIndex(index.xIndex, index.yIndex) != MapChipType::kBlock) {
			continue;
		}

		// 実際に接触したブロックの範囲を取得
		MapChipField::Rect rect = mapChipField_->GetRectByIndex(index.xIndex, index.yIndex);

		// プレイヤーの右端を、壁の左端の少し手前に合わせる
		float candidateMovementX = rect.left - worldTransform_.translation_.x - (kWidth / 2.0f + kMargin);

		resolvedMovementX = std::min(resolvedMovementX, candidateMovementX);

		hitWall = true;
	}

	if (hitWall) {
		info.MovementAmount.x = resolvedMovementX;
		info.isWallCollideX = true;
	}
}

// 左方向
void Player::MapCollisionCheckLeft(CollisionMapInfo& info) {
	if (info.MovementAmount.x >= 0.0f) {
		return;
	}

	// 移動後の中心座標
	Vector3 nextCenter = {
	    worldTransform_.translation_.x + info.MovementAmount.x,
	    worldTransform_.translation_.y + info.MovementAmount.y,
	    worldTransform_.translation_.z + info.MovementAmount.z,
	};

	Vector3 checkPositions[] = {
	    CornerPosition(nextCenter, kLeftTop),
	    CornerPosition(nextCenter, kLeftBottom),
	};

	// 床・天井を横壁として拾いにくくする
	checkPositions[0].z -= kMargin;
	checkPositions[1].z += kMargin;

	float resolvedMovementX = info.MovementAmount.x;
	bool hitWall = false;

	for (const Vector3& position : checkPositions) {
		MapChipField::IndexSet index = mapChipField_->GetMapChipIndexSetByPosition(position);

		if (mapChipField_->GetMapChipTypeByIndex(index.xIndex, index.yIndex) != MapChipType::kBlock) {
			continue;
		}

		MapChipField::Rect rect = mapChipField_->GetRectByIndex(index.xIndex, index.yIndex);

		// プレイヤーの左端を、壁の右端の少し手前に合わせる
		float candidateMovementX = rect.right - worldTransform_.translation_.x + (kWidth / 2.0f + kMargin);

		resolvedMovementX = std::max(resolvedMovementX, candidateMovementX);

		hitWall = true;
	}

	if (hitWall) {
		info.MovementAmount.x = resolvedMovementX;
		info.isWallCollideX = true;
	}
}

// 判定結果を反映させて移動させる
void Player::MoveReflectingResult(const CollisionMapInfo& info) {
	// 移動
	worldTransform_.translation_.x += info.MovementAmount.x;
	worldTransform_.translation_.z += info.MovementAmount.z;
	// 移動制限をかける
	worldTransform_.translation_.y = fixedY_;
}

// 天井に接触している時の処理
void Player::ContactWithCeiling(const CollisionMapInfo& info) {
	// 天井に当たったか
	if (info.isWallCollideZ) {
		// DebugText::GetInstance()->ConsolePrintf("hit ceiking\n");
		velocity_.z = 0.0f;
	}
}

// 壁に接触している時の処理
void Player::ContactWithWall(const CollisionMapInfo& info) {
	// 上下の壁に当たったか
	if (info.isWallCollideZ) {
		// DebugText::GetInstance()->ConsolePrintf("hit ceiking\n");
		velocity_.z = 0.0f;
	}

	// 左右の壁に当たったか
	if (info.isWallCollideX) {
		// DebugText::GetInstance()->ConsolePrintf("hit wall\n");
		velocity_.x = 0.0f;
	}
}

// 接地状態の切り替え
void Player::SwitchGroundingState(const CollisionMapInfo& info) {
	// 自キャラは接地状態か
	// 接地状態の処理
	if (onGround_) {
		// ジャンプ開始
		if (velocity_.y > 0.0f) {
			// 空中状態に切り替える
			onGround_ = false;

		} else {
			// 落下判定
			// 移動後の4つの角の座標
			std::array<Vector3, kNumCorner> positionsNew = {};

			// AL2_05_08スライド22の余白の追加をここに移動中
			for (uint32_t i = 0; i < positionsNew.size(); ++i) {
				positionsNew[i] = CornerPosition(
				    {worldTransform_.translation_.x + info.MovementAmount.x, worldTransform_.translation_.y + info.MovementAmount.y, worldTransform_.translation_.z + info.MovementAmount.z},
				    static_cast<Corner>(i));
			}

			MapChipType mapChipType;

			// 真下の当たり判定を取る
			bool hit = false;

			Vector3 pos;
			pos.x = positionsNew[kLeftBottom].x + 0.0f;
			pos.y = positionsNew[kLeftBottom].y - kMargin;
			pos.z = positionsNew[kLeftBottom].z + 0.0f;

			// 左下点の判定
			MapChipField::IndexSet indexSet = {};
			indexSet = mapChipField_->GetMapChipIndexSetByPosition(pos);
			mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.xIndex, indexSet.yIndex);
			if (mapChipType == MapChipType::kBlock) {
				hit = true;
			}

			pos.x = positionsNew[kRightBottom].x + 0.0f;
			pos.y = positionsNew[kRightBottom].y - kMargin;
			pos.z = positionsNew[kRightBottom].z + 0.0f;

			// 右下点の判定
			indexSet = mapChipField_->GetMapChipIndexSetByPosition(pos);
			mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.xIndex, indexSet.yIndex);
			if (mapChipType == MapChipType::kBlock) {
				hit = true;
			}
		}
	}
}

// ワールド座標取得
Vector3 Player::GetWorldPos() {
	Vector3 worldPos;

	// ワールド行列の平行移動成分を取得
	worldPos.x = worldTransform_.translation_.x;
	worldPos.y = worldTransform_.translation_.y;
	worldPos.z = worldTransform_.translation_.z;

	return worldPos;
}

AABB Player::GetAABB() {
	Vector3 worldPos = GetWorldPos();

	AABB aabb;

	aabb.min = {worldPos.x - kWidth / 2.0f, worldPos.y - kHeight / 2.0f, worldPos.z - kWidth / 2.0f};
	aabb.max = {worldPos.x + kWidth / 2.0f, worldPos.y + kHeight / 2.0f, worldPos.z + kWidth / 2.0f};

	return aabb;
}

// 敵との当たり判定
void Player::OnCollisionEnemy(Enemy* enemy) {
	// 攻撃中なら敵に触れても死なない
	if (IsAttack()) {
		return;
	}
	// 敵と接触したら死亡
	isDead_ = true;

	(void)enemy;
}

// 盾敵との当たり判定
void Player::OnCollisionShieldEnemy(ShieldEnemy* shieldEnemy) {
	// 攻撃中なら敵に触れても死なない
	if (IsAttack()) {
		return;
	}
	// 敵と接触したら死亡
	isDead_ = true;

	(void)shieldEnemy;
}

// マウスが指している水平面上の位置を求める
bool Player::TryGetGroundPosition(const KamataEngine::Vector2& mousePosition, float groundY, KamataEngine::Vector3& groundPosition) {

	if (!camera_ || viewportWidth_ <= 0.0f || viewportHeight_ <= 0.0f) {
		return false;
	}

	// ウィンドウ外のクリックは使わない
	if (mousePosition.x < 0.0f || mousePosition.x >= viewportWidth_ || mousePosition.y < 0.0f || mousePosition.y >= viewportHeight_) {
		return false;
	}

	// 画面座標を正規化デバイス座標へ変換する
	// X：左-1、右+1
	// Y：下-1、上+1
	const float x = mousePosition.x / viewportWidth_ * 2.0f - 1.0f;

	const float y = 1.0f - mousePosition.y / viewportHeight_ * 2.0f;

	// ワールド→ビュー→射影の逆変換
	const KamataEngine::Matrix4x4 viewProjection = KamataEngine::MathUtility::operator*(camera_->matView, camera_->matProjection);
	const KamataEngine::Matrix4x4 inverseViewProjection = KamataEngine::MathUtility::Inverse(viewProjection);

	// DirectXの奥行きは手前0、奥1
	const KamataEngine::Vector3 nearPosition = KamataEngine::MathUtility::TransformCoord(KamataEngine::Vector3{x, y, 0.0f}, inverseViewProjection);
	const KamataEngine::Vector3 farPosition = KamataEngine::MathUtility::TransformCoord(KamataEngine::Vector3{x, y, 1.0f}, inverseViewProjection);

	// 手前から奥へ向かうレイを作る
	const KamataEngine::Vector3 rayDirection = {
	    farPosition.x - nearPosition.x,
	    farPosition.y - nearPosition.y,
	    farPosition.z - nearPosition.z,
	};

	// 水平面とほぼ平行なら交点を求めない
	if (std::abs(rayDirection.y) < 0.0001f) {
		return false;
	}

	// nearPosition.y + rayDirection.y * t = groundY
	const float t = (groundY - nearPosition.y) / rayDirection.y;

	// レイの後方にある交点は使わない
	if (t < 0.0f) {
		return false;
	}

	groundPosition = {nearPosition.x + rayDirection.x * t,groundY,nearPosition.z + rayDirection.z * t,
	};

	return true;
}

void Player::UpdateAttackInput() {
	// 通常状態だけ攻撃を開始できる
	// 鞭の攻撃中もPlayerは通常状態のままなので移動できる
	if (!whip_ || isDead_ || behaivior_ != Behavior::kRoot) {
		return;
	}

	KamataEngine::Input* input = KamataEngine::Input::GetInstance();

	if (!input->IsTriggerMouse(0)) {
		return;
	}

	const KamataEngine::Vector2 mousePosition = input->GetMousePosition();

	KamataEngine::Vector3 groundPosition = {};

	if (!TryGetGroundPosition(mousePosition, aimGroundY_, groundPosition)) {
		return;
	}

	KamataEngine::Vector3 direction = {
	    groundPosition.x - worldTransform_.translation_.x,
	    0.0f,
	    groundPosition.z - worldTransform_.translation_.z,
	};

	const float lengthSquared = direction.x * direction.x + direction.z * direction.z;

	// プレイヤーと狙い先が重なる場合は攻撃しない
	if (lengthSquared < 0.0001f) {
		return;
	}

	const float length = std::sqrt(lengthSquared);

	direction.x /= length;
	direction.z /= length;

	// 攻撃中のリクエストを受け付けるかはWhipが判断する
	whip_->RequestAttack(direction);
}

// ノックバック要求を受け取る
void Player::RequestKnockBack(float direction) {
	knockBackDirection_ = direction;
	behaiviorRequest_ = Behavior::kKnockBack;
}

// 攻撃中かどうかを判定する
bool Player::IsAttack() {
	// 攻撃中
	if (attackPhase_ == AttackPhase::kDash) {
		return true;
	}
	// 攻撃してない
	return false;
}

// 攻撃を終了する
void Player::EndAttack() {
	// エフェクトを消す
	isAttackEffect_ = false;
	// スケールを元に戻す
	worldTransform_.scale_ = {2.0f, 2.0f, 2.0f};
	// 攻撃フェーズをリセット
	attackPhase_ = AttackPhase::kNone;
	// タイマーをリセット
	chargeTimer_ = 0.0f;
	dashTimer_ = 0.0f;
}