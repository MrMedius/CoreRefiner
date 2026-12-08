#pragma once
#include "Graphics.h"

#include <vector>

class ObjectBase;
namespace Rgph
{
	class RenderGraph;
}

// 开始页里正在使用的物体。从名册取回，自己留着指针，不交接。
class TitleManager
{
public:
	TitleManager(Graphics& gfx, Rgph::RenderGraph& rg);
	~TitleManager() = default;
	void Update(float dt);
	void Submit();

private:
	Graphics& gfx_;
	Rgph::RenderGraph& rg_;
	// 名册里取回的全部对象。Update 和 Submit 走这里。
	std::vector<ObjectBase*> objects;
	// 一起绕 Y 的六片弧面。地址也在 objects 里，这里不再 Update。
	std::vector<ObjectBase*> arcs;
	// 六片弧面共用的绕 Y 偏航，弧度。
	float yaw_{ 0.0f };
};
