#pragma once
#include "IModule.h"
#include "AttackBase.h"
#include "AttackTrail.h"
#include "Ball.h"
#include "EnemyBase.h"
#include "Graphics.h"
#include "ObjectCodex.h"
#include "RenderGraph.h"
#include "Solar.h"

#include <cstdint>

// 命中时给敌人加阳标记。加上之后不少于 10 个，就扣掉 10 个，在他的位置放出太阳。
// 屏幕内的敌人等白火焰飞出画面再记。出生时给宿主球追加一条白色条纹，并挂上按这一发编号上色的拖尾。
class Module_Element_GreaterYang : public IModule
{
public:
	// markCount 是这次命中加上的阳标记个数。damage 是太阳对每个画面内敌人扣的血。
	// gfx 和 rg 在池不够时用来再造拖尾和太阳。
	Module_Element_GreaterYang(AttackBase* owner, float markCount, float damage, Graphics& gfx, Rgph::RenderGraph& rg) noexcept
		:
		IModule(owner),
		markCount_(static_cast<int>(markCount)),
		damage_(damage),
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

	// 给被打中的敌人加阳标记。够 10 个就扣掉一轮，并在他的位置放出太阳。不看这次有没有打死。
	void OnHit(CharacterBase* other) override
	{
		EnemyBase* enemy = dynamic_cast<EnemyBase*>(other);
		if (enemy == nullptr || markCount_ <= 0)
		{
			return;
		}
		enemy->Marks().Add(AttackMark::Yang, markCount_);
		while (enemy->Marks().Trigger(AttackMark::Yang, kMarkTrigger_) > 0)
		{
			SpawnSolar_(*enemy);
		}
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

	// 在这只被打中的敌人位置取出太阳，再交给特效管理器。名单留到白火焰飞出画面。
	void SpawnSolar_(EnemyBase& hit) const
	{
		Solar* solar = ObjectCodex::SpawnPooled<Solar>(effect_Solar, gfx_, rg_);
		if (solar == nullptr)
		{
			return;
		}
		solar->Play(hit.GetWorldPosition(), damage_);
		ObjectCodex::Handoff(effect_Solar, solar);
	}

	// 这次命中要加上的阳标记个数。
	int markCount_{ 0 };
	// 交给太阳的固定伤害。不吃攻击加成。
	float damage_{ 0.0f };
	// 对象池扩容时传给拖尾和太阳。
	Graphics& gfx_;
	// 对象池扩容时传给拖尾和太阳。
	Rgph::RenderGraph& rg_;

	// 太阳的条纹颜色编号，白色。
	static constexpr std::uint32_t kColorId_{ 1u };
	// 阳标记够这个数才放一轮太阳，并扣掉这么多个。
	static constexpr int kMarkTrigger_{ 10 };
};
