#pragma once
#include "KamataEngine.h"
#include "Transform.h"
#include "temporaryAABB.h"

// 前方宣言
class MapChipField;

// マップとの当たり判定情報
struct WipCollisionMapInfo {
	bool isCeilingCollide = false;             // 天井衝突フラグ
	bool isLanding = false;                    // 着地フラグ
	bool isWallCollideX = false;               // 壁衝突フラグ
	bool isWallCollideZ = false;               // 壁衝突フラグ
	KamataEngine::Vector3 MovementAmount = {}; // 移動量
};

//// 角
//enum SectionCorner {
//	kRightBottom, // 右下
//	kLeftBottom,  // 左下
//	kRightTop,    // 右上
//	kLeftTop,     // 左上
//
//	kNumCorner // 要素数
//};

class Whip {
public:
	// コンストラクタ&デストラクタ
	Whip();
	~Whip();

	/// <summary>
	/// 
	/// </summary>
	/// <param name="model"></param>
	/// <param name="camera"></param>
	/// <param name="rootPosition"></param>
	void Initialize(KamataEngine::Model* model, KamataEngine::Camera* camera, const KamataEngine::Vector3& rootPosition);
	
	/// <summary>
	/// 
	/// </summary>
	/// <param name="rootPosition"></param>
	void Update(const KamataEngine::Vector3& rootPosition);
	
	/// <summary>
	/// 
	/// </summary>
	void Draw();

	/// <summary>
	/// 攻撃リクエスを実行
	/// 攻撃中は受け付けずfalseを返すこと
	/// </summary>
	/// <param name="attackDirection"></param>
	/// <returns></returns>
	bool RequestAttack(const KamataEngine::Vector3& attackDirection);

	// 攻撃中の棒が敵のAABBに接触しているか
	bool CheckAttackCollision(const AABB& enemyAABB) const;

	bool IsAttacking() const { return isAttacking_; }

	///// <summary>
	///// マップ衝突判定
	///// </summary>
	///// <param name="info">マップとの当たり判定情報</param>
	//void MapCollisionCheck(WipCollisionMapInfo& info);

	///// <summary>
	///// 指定した角の座標計算
	///// </summary>
	///// <param name="center">指定したい角の矩形の中心座標</param>
	///// <param name="corner">指定した角</param>
	//KamataEngine::Vector3 CornerPosition(const KamataEngine::Vector3& center, SectionCorner corner);

	//// 方向別のマップ衝突判定
	//void MapCollisionCheckTop(WipCollisionMapInfo& info);
	//void MapCollisionCheckBottom(WipCollisionMapInfo& info);
	//void MapCollisionCheckRight(WipCollisionMapInfo& info);
	//void MapCollisionCheckLeft(WipCollisionMapInfo& info);

	///// <summary>
	///// 判定結果を反映させて移動させる
	///// </summary>
	///// <param name="info">マップとの当たり判定情報</param>
	//void MoveReflectingResult(const WipCollisionMapInfo& info);

	///// <summary>
	///// 壁に接触している時の処理
	///// </summary>
	///// <param name="info">マップとの当たり判定情報</param>
	//void ContactWithWall(const WipCollisionMapInfo& info);

private:
	struct Node {
		KamataEngine::Vector3 pos;         // 現在の位置
		KamataEngine::Vector3 previousPos; // 前フレームの位置
	};

	/// <summary>
	/// 
	/// </summary>
	/// <param name="vector"></param>
	/// <returns></returns>
	float Length(KamataEngine::Vector3 vector);

	/// <summary>
	/// 距離拘束
	/// </summary>
	/// <param name="rootPos"></param>
	void SolveConstraints(const KamataEngine::Vector3& rootPos);

	/// <summary>
	/// 
	/// </summary>
	void UpdateTransforms();

	// 鞭の構成要素数
	static constexpr std::size_t kSegmentCount = 5;					// 棒の数
	static constexpr std::size_t kNodeCount = kSegmentCount + 1;

	// Transformクラス内の関数を使える様にする
	Transform transform_;

	// GameSceneから借りる。Whip側ではdeleteしない
	KamataEngine::Camera* camera_ = nullptr;
	KamataEngine::Model* model_ = nullptr;

	//// マップチップによるフィールド
	//MapChipField* mapChipField_ = nullptr;

	//// ワールド変換データ
	//KamataEngine::WorldTransform worldTransform_;

	// 
	std::array<Node, kNodeCount> nodes_ = {};
	std::array<KamataEngine::WorldTransform, kSegmentCount> segmentTransforms_;

	// 節一つの長さ
	float segmentLength_ = 3.0f;
	// 鞭の厚み
	float thickness_ = 0.5f;

	// 前フレームからの動きを残す割合
	float damping_ = 0.97f;

	// 通常時に残す慣性。小さいほど早く止まる
	float followDamping_ = 0.90f;

	// 停止と判定する根元の移動量。
	// 速度ではなく、1フレームあたりの距離。
	float stopMovementThreshold_ = 0.001f;

	// プレイヤー停止中に残す慣性
	float stoppedDamping_ = 0.50f;

	// プレイヤーの原点から見た表示高さ
	float heightOffset_ = 0.0f;

	// 棒の長さを補正する反復回数
	int constraintIterations_ = 16;

	/*--------------- 攻撃行動用 ---------------*/
	// 現在の経過時間から根元の棒の角度を求める
	float CalculateAttackAngle() const;

	// 節0と節1を攻撃用の位置に固定する
	void SetAttackNodes(const KamataEngine::Vector3& rootPos, float angle);

	bool isAttacking_ = false;

	// 攻撃経過時間
	float attackTimer_ = 0.0f;
	// 攻撃開始時の角度
	float attackStartAngle_ = 0.0f;
	// 攻撃中の角度
	float attackAimAngle_ = 0.0f;

	// 振りかぶりと振り抜きの時間
	float windupDuration_ = 0.15f;
	float swingDuration_ = 0.25f;

	// 狙う方向を基準とした開始側・終了側の角度。
	// 単位はラジアン。毎回、角度が増える方向へ振る。
	float windupAngleOffset_ = -1.6f;
	float swingEndAngleOffset_ = 1.2f;

	// 攻撃方向へ加える補助移動量
	float attackImpulse_ = 0.10f;

	// 次の節へ補助を伝えるまでの時間
	float attackImpulseDelay_ = 0.03f;

	// この攻撃で、各節へ補助を適用済みか
	std::array<bool, kNodeCount> attackImpulseApplied_ = {};

	// 根元の振り動作が終わった後も、攻撃扱いを続ける時間
	float attackFollowThroughDuration_ = 0.20f;
};