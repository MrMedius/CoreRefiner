#include "EffectManager.h"

#include "EffectBase.h"
#include "RingYin.h"
#include "ExecuteSphere.h"
#include "AttackTrail.h"
#include "Marker.h"
#include "RingLesserYin.h"
#include "Ember.h"
#include "YinHalo.h"
#include "Solar.h"
#include "Vortex.h"
#include "Pillar.h"
#include "HierarchySpawn.h"
#include "ObjectCodex.h"

EffectManager::EffectManager(Graphics& gfx, Rgph::RenderGraph& rg)
	:
	gfx_(gfx),
	rg_(rg)
{
	for (int i = 0; i < kPrepareCount; ++i)
	{
		PrepareStep(i);
	}
}

void EffectManager::PrepareStep(int index)
{
	// 先生成再关掉。没交出，所以不会进 effects。
	switch (index)
	{
	case 0:
		HierarchySpawn::WarmupPool<RingYin>(effect_Ring_Yin, kPoolCount_, gfx_, rg_);
		break;
	case 1:
		HierarchySpawn::WarmupPool<ExecuteSphere>(effect_ExecuteSphere, kPoolCount_, gfx_, rg_);
		break;
	case 2:
		HierarchySpawn::WarmupPool<AttackTrail>(effect_AttackTrail, kPoolCount_, gfx_, rg_);
		break;
	case 3:
		HierarchySpawn::WarmupPool<Marker>(effect_Marker, kPoolCount_, gfx_, rg_);
		break;
	case 4:
		HierarchySpawn::WarmupPool<RingLesserYin>(effect_Ring_LesserYin, kPoolCount_, gfx_, rg_);
		break;
	case 5:
		HierarchySpawn::WarmupPool<Ember>(effect_Ember, kPoolCount_, gfx_, rg_);
		break;
	case 6:
		HierarchySpawn::WarmupPool<YinHalo>(effect_YinHalo, kPoolCount_, gfx_, rg_);
		break;
	case 7:
		HierarchySpawn::WarmupPool<Solar>(effect_Solar, kPoolCount_, gfx_, rg_);
		break;
	case 8:
		HierarchySpawn::WarmupPool<Vortex>(effect_Vortex, kPoolCount_, gfx_, rg_);
		break;
	case 9:
		HierarchySpawn::WarmupPool<Pillar>(effect_YangPillar, kPoolCount_, gfx_, rg_);
		break;
	default:
		break;
	}
}

void EffectManager::ClaimEffect()
{
	for (EffectBase* fx : ObjectCodex::TakeHandoff<EffectBase>())
	{
		if (fx == nullptr || !fx->IsActive())
		{
			continue;
		}
		bool tracked = false;
		for (EffectBase* existing : effects)
		{
			if (existing == fx)
			{
				tracked = true;
				break;
			}
		}
		if (!tracked)
		{
			effects.push_back(fx);
		}
	}
}

void EffectManager::Update(float dt)
{
	// 特效在攻击更新里生成。特效更新在那之后，所以当帧就能播。
	ClaimEffect();
	for (int i = 0; i < static_cast<int>(effects.size()); ++i)
	{
		EffectBase* fx = effects[i];
		if (fx != nullptr && fx->IsActive())
		{
			fx->Update(dt);
		}
		else
		{
			effects.erase(effects.begin() + i);
			--i;
		}
	}
}

void EffectManager::Submit()
{
	for (EffectBase* fx : effects)
	{
		if (fx != nullptr && fx->IsActive())
		{
			fx->Submit();
		}
	}
}

void EffectManager::Reset()
{
	for (EffectBase* fx : effects)
	{
		if (fx != nullptr && fx->IsActive())
		{
			fx->Deactivate();
		}
	}
	effects.clear();
	for (EffectBase* fx : ObjectCodex::TakeHandoff<EffectBase>())
	{
		if (fx != nullptr && fx->IsActive())
		{
			fx->Deactivate();
		}
	}
}
