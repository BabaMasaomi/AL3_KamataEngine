#include "Whip.h"
#include <cassert>
#include <cmath>
#include <numbers>

Whip::Whip() {}
Whip::~Whip() {}

// KamataEngine::を毎回入力しなくてもいい様にする
using namespace KamataEngine;

void Whip::Initialize(KamataEngine::Model* model, KamataEngine::Camera* camera, const KamataEngine::Vector3& rootPos) {

	assert(model);
	assert(camera);

	model_ = model;
	camera_ = camera;

	Vector3 root = rootPos;
	root.y += heightOffset_;

	// 最初はプレイヤーから-Z方向へ伸ばして配置する
	for (std::size_t i = 0; i < kNodeCount; ++i) {
		const Vector3 pos = {root.x, root.y, root.z - segmentLength_ * static_cast<float>(i)};

		nodes_[i].pos = pos;
		nodes_[i].previousPos = pos;
	}

	for (auto& worldTransform : segmentTransforms_) {
		worldTransform.Initialize();
	}

	//
	isAttacking_ = false;
	attackTimer_ = 0.0f;

	// Transformを更新
	UpdateTransforms();
}

void Whip::Update(const KamataEngine::Vector3& rootPos) {
	// プレイヤーから受け取った位置をコピーしておく
	Vector3 root = rootPos;
	// このフレーム中で鞭の根元を固定する位置を求める
	root.y += heightOffset_;

	// このフレーム中は、攻撃終了処理まで状態を維持する
	const bool attackingThisFrame = isAttacking_;

	// RequestAttack()で保存した角度から、単位方向ベクトルを作る
	const Vector3 attackDirection = {std::sin(attackAimAngle_), 0.0f, std::cos(attackAimAngle_)};

	// 攻撃フレーム中なら
	if (attackingThisFrame) {
		// 前フレームの根元からの移動量
		const KamataEngine::Vector3 rootMovement = {root.x - nodes_[0].pos.x, 0.0f, root.z - nodes_[0].pos.z};

		// 位置と履歴を同じだけ移す。
		// 位置差が維持されるので、鞭自体の慣性は失われない。
		for (Node& node : nodes_) {
			node.pos.x += rootMovement.x;
			node.pos.z += rootMovement.z;

			node.previousPos.x += rootMovement.x;
			node.previousPos.z += rootMovement.z;
		}
	}

	// 通常時は節1以降、攻撃中は節2以降を自由に動かす
	const std::size_t firstFreeNode = attackingThisFrame ? 2 : 1;

	// 根元以外の節を慣性で動かす
	for (std::size_t i = firstFreeNode; i < kNodeCount; ++i) {
		Node& node = nodes_[i];

		// 移動前の位置を保存
		const Vector3 current = node.pos;

		// 現在位置と前回の位置の差を、慣性による移動量として計算
		const Vector3 movement = {(current.x - node.previousPos.x) * damping_, 0.0f, (current.z - node.previousPos.z) * damping_};

		// 今フレームの移動前の位置を、次フレームで使うために保存
		node.previousPos = current;

		// 計算した慣性移動量を、現在座標へ加える
		node.pos.x += movement.x;
		node.pos.z += movement.z;

		if (attackingThisFrame && !attackImpulseApplied_[i]) {
			// 節2を最初に、その後の節を順番に補助する
			const float impulseTime = attackImpulseDelay_ * static_cast<float>(i - 2);

			if (attackTimer_ >= impulseTime) {
				node.pos.x += attackDirection.x * attackImpulse_;
				node.pos.z += attackDirection.z * attackImpulse_;

				// この節には今回の攻撃で再適用しない
				attackImpulseApplied_[i] = true;
			}
		}

		// y座標は根元に合わせて固定
		node.pos.y = root.y;
		// 保存した位置も、y座標を合わせておく
		node.previousPos.y = root.y;
	}

	if (attackingThisFrame) {
		// 制御前の節1の位置を保存する。
		// 攻撃終了後に振り動作の慣性を引き継ぐために使う。
		nodes_[1].previousPos = nodes_[1].pos;

		attackTimer_ += 1.0f / 60.0f;

		SetAttackNodes(root, CalculateAttackAngle());
	}

	// 棒が伸び縮みしてしまうため、距離拘束を実行
	SolveConstraints(root);

	// ワールド行列を計算し、行列を定数バッファに転送
	UpdateTransforms();

	// 攻撃行動の終了と、攻撃判定の終了をずらす
	const float attackDuration = windupDuration_ + swingDuration_ + attackFollowThroughDuration_;

	if (attackingThisFrame && attackTimer_ >= attackDuration) {
		isAttacking_ = false;
	}
}

/*-------------------- 距離拘束 --------------------*/
void Whip::SolveConstraints(const KamataEngine::Vector3& rootPos) {
	// 根元はプレイヤーに固定する
	nodes_[0].pos = rootPos;
	nodes_[0].previousPos = rootPos;

	for (int iteration = 0; iteration < constraintIterations_; ++iteration) {

		for (std::size_t i = 0; i < kSegmentCount; ++i) {
			// 棒0は攻撃処理で長さと角度を設定済み
			if (isAttacking_ && i == 0) {
				continue;
			}

			// aが今回の数iterationの節、bが一つ先の節
			Node& a = nodes_[i];
			Node& b = nodes_[i + 1];

			// 差分
			Vector3 difference = {b.pos.x - a.pos.x, 0.0f, b.pos.z - a.pos.z};
			// 距離
			float distance = Length(difference);

			// 同じ位置になった場合も補正方向を作る
			if (distance < 0.0001f) {
				difference = {0.0f, 0.0f, -1.0f};
				distance = 1.0f;
			}

			// 振れる方向
			const Vector3 direction = {difference.x / distance, 0.0f, difference.z / distance};

			// bが本来あるべき位置との差
			const Vector3 correction = {
			    b.pos.x - (a.pos.x + direction.x * segmentLength_),
			    0.0f,
			    b.pos.z - (a.pos.z + direction.z * segmentLength_),
			};

			if (i == 0 || (isAttacking_ && i == 1)) {
				// 根元は動かせないので、bだけを補正する
				b.pos.x -= correction.x;
				b.pos.z -= correction.z;

			} else {
				// 根元以外は両方を半分ずつ補正する
				a.pos.x += correction.x * 0.5f;
				a.pos.z += correction.z * 0.5f;

				b.pos.x -= correction.x * 0.5f;
				b.pos.z -= correction.z * 0.5f;
			}
		}
	}

	// 全ての節の高さを統一する
	for (Node& node : nodes_) {
		node.pos.y = rootPos.y;
	}
}

/*-------------------- 攻撃リクエスを実行 --------------------*/
bool Whip::RequestAttack(const KamataEngine::Vector3& attackDirection) {
	// 現在攻撃中ならfalseを返す
	if (isAttacking_) {
		return false;
	}

	const float lengthSquared = attackDirection.x * attackDirection.x + attackDirection.z * attackDirection.z;

	if (lengthSquared < 0.0001f) {
		return false;
	}

	// +Zを0とする狙い角度
	attackAimAngle_ = std::atan2(attackDirection.x, attackDirection.z);

	// 現在の0番目の棒の角度を保存する
	const float dx = nodes_[1].pos.x - nodes_[0].pos.x;
	const float dz = nodes_[1].pos.z - nodes_[0].pos.z;

	attackStartAngle_ = dx * dx + dz * dz > 0.0001f ? std::atan2(dx, dz) : attackAimAngle_;

	// 振りかぶり先に対して、近い角度表現へそろえる。
	// -πと+πをまたぐ際の不要な一回転を防ぐ。
	const float windupAngle = attackAimAngle_ + windupAngleOffset_;

	const float twoPi = 2.0f * std::numbers::pi_v<float>;

	// 攻撃の開始角度を
	attackStartAngle_ = windupAngle + std::remainder(attackStartAngle_ - windupAngle, twoPi);

	attackTimer_ = 0.0f;

	// 新しい攻撃では、各節へ再び補助を加えられるようにする
	attackImpulseApplied_.fill(false);
	isAttacking_ = true;

	return true;
}

/*-------------------- 攻撃角度を計算 --------------------*/
float Whip::CalculateAttackAngle() const {
	const float windupAngle = attackAimAngle_ + windupAngleOffset_;

	if (attackTimer_ < windupDuration_) {
		const float t = attackTimer_ / windupDuration_;

		// 滑らかに振りかぶる
		const float eased = t * t * (3.0f - 2.0f * t);

		return attackStartAngle_ + (windupAngle - attackStartAngle_) * eased;
	}

	float t = (attackTimer_ - windupDuration_) / swingDuration_;

	if (t > 1.0f) {
		t = 1.0f;
	}

	const float endAngle = attackAimAngle_ + swingEndAngleOffset_;

	// この試作では一定の角速度で振り抜く
	return windupAngle + (endAngle - windupAngle) * t;
}

/*-------------------- 節の0と1番目を攻撃用の位置に固定 --------------------*/
void Whip::SetAttackNodes(const KamataEngine::Vector3& rootPos, float angle) {
	//
	nodes_[0].pos = rootPos;
	nodes_[0].previousPos = rootPos;

	// 棒0の長さを保ち、節1を円弧上へ配置する
	nodes_[1].pos = {
	    rootPos.x + std::sin(angle) * segmentLength_,
	    rootPos.y,
	    rootPos.z + std::cos(angle) * segmentLength_,
	};
}

/*-------------------- Transformを更新 --------------------*/
void Whip::UpdateTransforms() {
	for (std::size_t i = 0; i < kSegmentCount; ++i) {
		// aが今回の数iの節、bが一つ先の節
		const Vector3& a = nodes_[i].pos;
		const Vector3& b = nodes_[i + 1].pos;

		// 差分
		const Vector3 difference = {
		    b.x - a.x,
		    0.0f,
		    b.z - a.z,
		};

		WorldTransform& worldTransform = segmentTransforms_[i];

		// 棒の中心を2つの節の中点へ置く
		worldTransform.translation_ = {
		    (a.x + b.x) * 0.5f,
		    (a.y + b.y) * 0.5f,
		    (a.z + b.z) * 0.5f,
		};

		// 一辺1の立方体を、節間の長さまで伸ばす
		worldTransform.scale_ = {thickness_, thickness_, Length(difference)};

		// モデルの+Z方向を、次の節へ向ける
		worldTransform.rotation_ = {0.0f, std::atan2(difference.x, difference.z), 0.0f};

		// ワールド行列を計算し、行列を定数バッファに転送
		transform_.worldMatrixUpdate(worldTransform);
	}
}

/*-------------------- 攻撃中の棒が敵のAABBに接触しているか --------------------*/
bool Whip::CheckAttackCollision(const AABB& enemyAABB) const {
	if (!isAttacking_) {
		return false;
	}

	// 半分の厚み
	const float halfThickness = thickness_ * 0.5f;

	// 敵の中心
	const float enemyCenterX = (enemyAABB.min.x + enemyAABB.max.x) * 0.5f;
	const float enemyCenterZ = (enemyAABB.min.z + enemyAABB.max.z) * 0.5f;
	// と半サイズ
	const float enemyHalfX = (enemyAABB.max.x - enemyAABB.min.x) * 0.5f;
	const float enemyHalfZ = (enemyAABB.max.z - enemyAABB.min.z) * 0.5f;

	for (std::size_t i = 0; i < kSegmentCount; ++i) {
		const Vector3& a = nodes_[i].pos;
		const Vector3& b = nodes_[i + 1].pos;

		// 現在の鞭は全節が同じ高さにある
		const float centerY = (a.y + b.y) * 0.5f;

		if (centerY + halfThickness < enemyAABB.min.y || centerY - halfThickness > enemyAABB.max.y) {
			continue;
		}

		const float dx = b.x - a.x;
		const float dz = b.z - a.z;
		const float length = std::sqrt(dx * dx + dz * dz);

		if (length < 0.0001f) {
			continue;
		}

		// 棒の長さ方向の単位ベクトル
		const float ux = dx / length;
		const float uz = dz / length;

		// 棒の幅方向の単位ベクトル
		const float vx = -uz;
		const float vz = ux;

		const float halfLength = length * 0.5f;

		// 棒の中心から敵の中心への差
		const float tx = enemyCenterX - (a.x + b.x) * 0.5f;
		const float tz = enemyCenterZ - (a.z + b.z) * 0.5f;

		// X軸上で重なっているか
		if (std::abs(tx) > enemyHalfX + halfLength * std::abs(ux) + halfThickness * std::abs(vx)) {
			continue;
		}

		// Z軸上で重なっているか
		if (std::abs(tz) > enemyHalfZ + halfLength * std::abs(uz) + halfThickness * std::abs(vz)) {
			continue;
		}

		// 棒の長さ方向で重なっているか
		if (std::abs(tx * ux + tz * uz) > halfLength + enemyHalfX * std::abs(ux) + enemyHalfZ * std::abs(uz)) {
			continue;
		}

		// 棒の幅方向で重なっているか
		if (std::abs(tx * vx + tz * vz) > halfThickness + enemyHalfX * std::abs(vx) + enemyHalfZ * std::abs(vz)) {
			continue;
		}

		// いずれか1本に接触していれば命中
		return true;
	}

	return false;
}

/*-------------------- 描画 --------------------*/
void Whip::Draw() {
	// 棒の数反復して描画する
	for (const auto& worldTransform : segmentTransforms_) {
		model_->Draw(worldTransform, *camera_);
	}
}

float Whip::Length(Vector3 vector) { return sqrtf(vector.x * vector.x + vector.y * vector.y + vector.z * vector.z); }