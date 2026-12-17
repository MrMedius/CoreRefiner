#pragma once
#include "Graphics.h"

#include <vector>

class EffectBase;
namespace Rgph
{
	class RenderGraph;
}

// 已开始播放的特效。池里预热、还没交出的不在这里。白环是攻击，不在这里。
class EffectManager
{
public:
	EffectManager(Graphics& gfx, Rgph::RenderGraph& rg);
	~EffectManager() = default;

	// 十种特效各一步。顺序是阴环、黑球、拖尾、标志、少阴环、火焰、黑环、太阳、漩涡、光柱。
	static constexpr int kPrepareCount = 10;
	// index 是上面的步号。造好就关掉，不放进播放名单。
	void PrepareStep(int index);

	void Update(float dt);
	void Submit();
	// 离开战斗时把还在播放的特效收回池里。指针留着，下次再复用。
	void Reset();

private:
	// 取走所有待认领的 EffectBase，放进 effects。已经停用或已经在名单里的不放。
	void ClaimEffect();

	Graphics& gfx_;
	Rgph::RenderGraph& rg_;
	// 正在播放的特效。播完后从这里拿掉。
	std::vector<EffectBase*> effects;
	// 每种特效预热的个数。一次放出更多时，池会再造。
	static constexpr int kPoolCount_{ 8 };
};
