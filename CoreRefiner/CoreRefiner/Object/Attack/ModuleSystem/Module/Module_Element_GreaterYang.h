#pragma once
#include "IModule.h"
#include "AttackBase.h"
#include "AttackTrail.h"
#include "Ball.h"
#include "EnemyBase.h"
#include "Graphics.h"
#include "ObjectCodex.h"
#include "RenderGraph.h"

#include <cstdint>

// 命中时给敌人加阳标记。这一步不消耗，不扣血，也不放环。
// 出生时给宿主球追加一条白色条纹，并挂上一串按这一发编号上色的拖尾。
class Module_Element_GreaterYang : public IModule
{
public:
	// markCount 是这次命中加上的阳标记个数。
	// gfx 和 rg 在池不够时用来再造拖尾。
	Module_Element_GreaterYang(AttackBase* owner, float markCount, Graphics& gfx, Rgph::RenderGraph& rg) noexcept
		:
		IModule(owner),
		markCount_(static_cast<int>(markCount)),
		gfx_(gfx),
		rg_(rg)
	{}

	// 给宿主球追加一条白色条纹，再挂上拖尾。别的球不改。
	void OnSpawn() override
	{
		if (Ball* ball = dynamic_cast<Ball*>(GetOwner()))
		{
			ball->AppendColorId(kColorId_);
		}
		AttachTrail_();
	}

	// 只给被打中的敌人加阳标记。不消耗格子里已经有的个数。
	void OnHit(CharacterBase* other) override
	{
		EnemyBase* enemy = dynamic_cast<EnemyBase*>(other);
		if (enemy == nullptr || markCount_ <= 0)
		{
			return;
		}
		enemy->Marks().Add(AttackMark::Yang, markCount_);
	}

private:
	// 从池里取出一条拖尾，交给这一发的编号，挂到这发攻击上。宿主关闭时它跟着关掉。
	void AttachTrail_() const
	{
		AttackBase* host = GetOwner();
		if (host == nullptr)
		{
			return;
		}
		AttackTrail* trail = ObjectCodex::SpawnPooled<AttackTrail>(effect_AttackTrail, gfx_, rg_);
		if (trail == nullptr)
		{
			return;
		}
		if (Ball* ball = dynamic_cast<Ball*>(host))
		{
			trail->SetShade(ball->Shade());
		}
		trail->SetParent(host);
	}

	// 这次命中要加上的阳标记个数。
	int markCount_{ 0 };
	// 对象池扩容时传给拖尾。
	Graphics& gfx_;
	// 对象池扩容时传给拖尾。
	Rgph::RenderGraph& rg_;

	// 太阳的条纹颜色编号，白色。
	static constexpr std::uint32_t kColorId_{ 1u };
};
