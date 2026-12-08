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
	// 实壁、窗口和标题都在这里。
	std::vector<ObjectBase*> objects;
	// 没有父物体的那些共用的绕 Y 偏航，弧度。
	float yaw_{ 0.0f };
};
