#include "TitleManager.h"

#include "ObjectBase.h"
#include "ObjectCodex.h"
#include "RenderGraph.h"
#include "Title/TitleShell.h"
#include "Framework/Helpers/Mathematics/Math.h"

namespace
{
	// 每秒 10 度。
	constexpr float kYawSpeed = 10.0f * PI / 180.0f;
	// 一瓣 60 度。起始经度比中心早半瓣。
	constexpr float kHalfSpan = PI / 6.0f;
	// 三瓣中心：0°、120°、240°。
	constexpr float kCenters[3] = { 0.0f, 2.0f * PI / 3.0f, 4.0f * PI / 3.0f };
}

TitleManager::TitleManager(Graphics& gfx, Rgph::RenderGraph& rg)
	:
	gfx_(gfx),
	rg_(rg)
{
	for (int i = 0; i < 3; ++i)
	{
		// 名册里已经有的会直接交回，不会再做一瓣。
		objects.push_back(ObjectCodex::AcquirePersistent<TitleShell>(
			Title_Shell, gfx_, rg_, kCenters[i] - kHalfSpan));
	}
}

void TitleManager::Update(float dt)
{
	yaw_ += kYawSpeed * dt;
	for (ObjectBase* object : objects)
	{
		if (object == nullptr || !object->IsActive())
		{
			continue;
		}
		// 挂在别的物体上的跟着父物体转，这里不再写偏航。
		if (object->GetParent() == nullptr)
		{
			// x 是 pitch，y 是 yaw。只绕 Y。
			object->GetTransform().SetRotationRaw({ 0.0f, yaw_, 0.0f });
		}
		object->Update(dt);
	}
}

void TitleManager::Submit()
{
	for (ObjectBase* object : objects)
	{
		if (object != nullptr && object->IsActive())
		{
			object->Submit();
		}
	}
}
