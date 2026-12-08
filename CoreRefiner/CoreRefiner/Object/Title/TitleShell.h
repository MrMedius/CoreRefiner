#pragma once
#include "Drawable.h"
#include "ObjectBase.h"
#include "RenderGraph.h"
#include "Channels.h"
#include "VisualComponent.h"

#include <string>

// 开始页一瓣厚弧面。经度范围在构造时烤进网格。不写阴影。
class TitleShell_Shape : public Drawable
{
public:
	// lonStart 是这条弧的起始经度，弧度。0 在 +Z，增大转向 +X。跨度是 60 度。
	// inner、outer 是内半径和外半径。shaderName 是像素着色器文件名。
	TitleShell_Shape(Graphics& gfx, float lonStart, float inner, float outer, const std::string& shaderName);
	DirectX::XMMATRIX GetTransformXM() const noexcept override;
};

// 开始页的一瓣弧面。外形只给它用。不写阴影，不碰撞。
class TitleShell : public ObjectBase
{
public:
	// lonStart 是这条弧的起始经度，弧度。inner、outer 是内半径和外半径。shaderName 是像素着色器文件名。
	TitleShell(Graphics& gfx, Rgph::RenderGraph& rg, float lonStart, float inner, float outer, const std::string& shaderName, Object_Type_Tag tag = Title_Shell)
		:
		ObjectBase(tag)
	{
		auto shape = std::make_unique<TitleShell_Shape>(gfx, lonStart, inner, outer, shaderName);
		shape->LinkTechniques(rg);
		// 只画到 titleLit。不写入阴影图。
		AddComponent<VisualComponent>(std::move(shape), Chan::main, false, false);
	}

	void OnEnable(void) override {}

	void Update(float dt) override
	{
		ObjectBase::Update(dt);
	}

	void Submit(void) override
	{
		ObjectBase::Submit();
	}
};
