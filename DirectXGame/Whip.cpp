#include "Whip.h"
#include <cassert>
#include <cmath>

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
	UpdateTransforms();
}

void Whip::Update(const KamataEngine::Vector3& rootPos) {
	Vector3 root = rootPos;
	root.y += heightOffset_;

	// 根元以外の節を慣性で動かす
	for (std::size_t i = 1; i < kNodeCount; ++i) {
		Node& node = nodes_[i];

		const Vector3 current = node.pos;

		const Vector3 movement = {
		    (current.x - node.previousPos.x) * damping_,
		    0.0f,
		    (current.z - node.previousPos.z) * damping_,
		};

		node.previousPos = current;

		node.pos.x += movement.x;
		node.pos.z += movement.z;
		node.pos.y = root.y;

		node.previousPos.y = root.y;
	}

	SolveConstraints(root);
	UpdateTransforms();
}

/*-------------------- 距離拘束 --------------------*/
void Whip::SolveConstraints(const KamataEngine::Vector3& rootPos) {
	// 根元はプレイヤーに固定する
	nodes_[0].pos = rootPos;
	nodes_[0].previousPos = rootPos;

	for (int iteration = 0; iteration < constraintIterations_; ++iteration) {

		for (std::size_t i = 0; i < kSegmentCount; ++i) {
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

			if (i == 0) {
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

		// 行列を定数バッファに転送
		transform_.worldMatrixUpdate(worldTransform);
	}
}

void Whip::Draw() {
	// 節と棒の数反復して描画する
	for (const auto& worldTransform : segmentTransforms_) {
		model_->Draw(worldTransform, *camera_);
	}
}

float Whip::Length(Vector3 vector) { return sqrtf(vector.x * vector.x + vector.y * vector.y + vector.z * vector.z); }