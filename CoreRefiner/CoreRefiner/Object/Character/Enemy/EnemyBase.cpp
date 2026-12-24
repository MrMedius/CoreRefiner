#include "EnemyBase.h"
#include "ObjectCodex.h"
#include "ColliderComponentBase.h"
#include "Framework/Helpers/Mathematics/Collision3D.h"
#include "Framework/Helpers/Mathematics/XMath.h"

// 复用基类场地/对弹，再解算敌人互挤。对玩家不写位置、不消速度（Player 调 ShoveXZ）。
// 互挤只改 X/Z。踩在另一只敌人头上不再当成落地，也不会把对方往下压。
// 重叠后按真实穿透深度慢慢滑开，不在一帧里推完整段。
void EnemyBase::MapItemCollide()
{
	CharacterBase::MapItemCollide();

	auto* selfCol = GetComponent<ColliderComponentBase>();
	if (selfCol == nullptr || !selfCol->IsEnabled())
	{
		return;
	}
	if (selfCol->GetCollideType() != Collider3D::CollideType::Box)
	{
		return;
	}

	std::vector<CharacterBase*> mapCharacters;
	for (auto tag : kCharacterTags)
	{
		auto found = ObjectCodex::FindActiveObjectsByTag<CharacterBase>(tag);
		mapCharacters.reserve(mapCharacters.size() + found.size());
		mapCharacters.insert(mapCharacters.end(), found.begin(), found.end());
	}

	// 每帧只修正穿透的一部分。1 是一次推完，越小滑得越慢。
	constexpr float kSeparateSoft_ = 0.3f;
	// 一对敌人这一帧最多沿水平方向推开这么远，避免重叠很深时瞬移。
	constexpr float kMaxSeparatePush_ = 0.08f;
	// 水平距离小于这个值时，当成中心重合，改用固定方向分开。
	constexpr float kSameCenterEps_ = 1.0e-4f;

	for (auto* c : mapCharacters)
	{
		auto* cCol = c->GetComponent<ColliderComponentBase>();
		if (this == c || GetIsDeath() || c->GetIsDeath() ||
			c->GetTag() == character_Player ||
			cCol == nullptr || !cCol->IsEnabled())
		{
			continue;
		}

		if (!CollisionSystem::IsOverlap(selfCol->GetVolume(), cCol->GetVolume()))
		{
			continue;
		}

		// 上一对可能已经挪过自己。每次都重新读位置。
		const auto selfPos = GetPosition();
		const auto otherPos = c->GetPosition();
		const float dx = selfPos.x - otherPos.x;
		const float dz = selfPos.z - otherPos.z;
		const float distSq = dx * dx + dz * dz;

		// n 把自身推出对方。depth 是沿 n 的穿透深度。
		DirectX::XMFLOAT3 n{};
		float depth = 0.0f;
		const bool separated = CollisionSystem::TrySeparate(
			selfCol->GetVolume(),
			cCol->GetVolume(),
			n,
			depth);

		// away 是自己离开对方的水平方向。最短分离轴接近竖直，或中心重合时，改用中心连线。
		DirectX::XMFLOAT3 away{ n.x, 0.0f, n.z };
		if (!separated || !NormalizeXZ(away))
		{
			away = { dx, 0.0f, dz };
			if (distSq <= kSameCenterEps_ * kSameCenterEps_ || !NormalizeXZ(away))
			{
				away = (this < c)
					? DirectX::XMFLOAT3{ 1.0f, 0.0f, 0.0f }
					: DirectX::XMFLOAT3{ -1.0f, 0.0f, 0.0f };
			}
		}

		if (separated && depth > 0.0f)
		{
			// 双方各自处理这一对，所以每边只推一半，再乘软系数。
			float push = depth * 0.5f * kSeparateSoft_;
			if (push > kMaxSeparatePush_)
			{
				push = kMaxSeparatePush_;
			}
			auto next = selfPos;
			next.x += away.x * push;
			next.z += away.z * push;
			SetPosition(next);
			selfCol->SyncFromOwner();
		}

		// 消掉朝对方钻进去的水平速度。竖直速度留给重力和落地。
		const float vn = MoveVelocity.x * away.x + MoveVelocity.z * away.z;
		if (vn < 0.0f)
		{
			MoveVelocity.x -= vn * away.x;
			MoveVelocity.z -= vn * away.z;
		}
	}
}
