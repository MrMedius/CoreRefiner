#pragma once

#include "IModuleNode.h"
#include "IModuleZone.h"
#include "ModuleFieldCanvas.h"

#include <cstddef>
#include <DirectXMath.h>
#include <memory>
#include <utility>
#include <vector>

class Graphics;

namespace Rgph
{
	class RenderGraph;
}

class ModuleField : public IModuleZone
{
public:
	static constexpr float kHalfExtent = 150.0f;
	// 战斗相画布/棋子世界 Scale，不改像素分辨率。
	static constexpr float kCombatVisualScale = 0.5f;

	ModuleField() = default;
	~ModuleField() override = default;

	ModuleField(const ModuleField&) = delete;
	ModuleField& operator=(const ModuleField&) = delete;

	template <typename T, typename... Args>
	T* AddNode(Args&&... args)
	{
		auto node = std::make_unique<T>(std::forward<Args>(args)...);
		T* raw = node.get();
		nodes_.push_back(std::move(node));
		return raw;
	}

	[[nodiscard]] IModuleNode* GetCore() const noexcept
	{
		for (const auto& n : nodes_)
		{
			if (n != nullptr && n->IsCore())
			{
				return n.get();
			}
		}
		return nullptr;
	}

	[[nodiscard]] ZoneId GetZoneId() const noexcept override { return ZoneId::Field; }

	[[nodiscard]] std::size_t GetNodeCount() const noexcept override { return nodes_.size(); }

	[[nodiscard]] IModuleNode* GetNode(std::size_t index) const noexcept override
	{
		return (index < nodes_.size()) ? nodes_[index].get() : nullptr;
	}

	[[nodiscard]] DirectX::XMFLOAT3 GetOrigin() const noexcept override { return origin_; }

	// origin 即中心；半宽半高为 kHalfExtent * visualScale_。
	[[nodiscard]] BoundsWorld GetBoundsWorld() const noexcept override;

	[[nodiscard]] ModuleFieldCanvas* GetCanvas() noexcept { return canvas_.get(); }
	[[nodiscard]] const ModuleFieldCanvas* GetCanvas() const noexcept { return canvas_.get(); }

	[[nodiscard]] std::unique_ptr<IModuleNode> TakeNode(std::size_t index)
	{
		if (index >= nodes_.size())
		{
			return nullptr;
		}
		std::unique_ptr<IModuleNode> out = std::move(nodes_[index]);
		nodes_.erase(nodes_.begin() + static_cast<std::ptrdiff_t>(index));
		return out;
	}

	[[nodiscard]] std::unique_ptr<IModuleNode> TakeNode(IModuleNode* node) override
	{
		if (node == nullptr)
		{
			return nullptr;
		}
		for (std::size_t i = 0; i < nodes_.size(); ++i)
		{
			if (nodes_[i].get() == node)
			{
				return TakeNode(i);
			}
		}
		return nullptr;
	}

	[[nodiscard]] bool TryAcceptDrop(
		std::unique_ptr<IModuleNode>& node,
		DirectX::XMFLOAT2 localPos) override;

	void TickAllCooldowns(float dt)
	{
		for (auto& n : nodes_)
		{
			if (n != nullptr)
			{
				n->TickCooldown(dt);
			}
		}
	}

	void ResetAllCooldowns() noexcept
	{
		for (auto& n : nodes_)
		{
			if (n != nullptr)
			{
				n->ResetCooldown();
			}
		}
	}

	void ClearWaves() noexcept
	{
		if (canvas_ != nullptr)
		{
			canvas_->ClearWaves();
		}
	}

	void SetWavesLocal(
		const DirectX::XMFLOAT2* centers,
		const float* radii,
		unsigned count,
		float fieldSide = ModuleFieldCanvas::kDefaultFieldSide) noexcept
	{
		if (canvas_ != nullptr)
		{
			canvas_->SetWavesLocal(centers, radii, count, fieldSide);
		}
	}

	// shop 为真时改用商店着色器，为假时回到战斗着色器。画布还没创建时不做事。
	void SetShopShader(bool shop) noexcept
	{
		if (canvas_ != nullptr)
		{
			canvas_->SetShopShader(shop);
		}
	}

	// 关掉预览圆盘，并清掉环的进度。画布还没创建时只清进度。
	void ClearPreview() noexcept
	{
		previewInstanceId_ = 0;
		previewRingRadius_ = 0.0f;
		if (canvas_ != nullptr)
		{
			canvas_->ClearPreview();
		}
	}

	// 按鼠标是否落在本区 Node 的 Icon 上，更新最大范围圆盘和反复扩散的环。
	// mouseGame 是鼠标的游戏坐标。dt 是这一帧的秒数。没有落到 Icon 上时关掉预览。
	void UpdateHoverPreview(DirectX::XMFLOAT2 mouseGame, float dt);

	// 按被拖 Node 的世界坐标更新预览。node 可以来自仓库或商店。
	// worldCenter 是这颗 Node 的中心。dt 是这一帧的秒数。
	void UpdateDragPreview(const IModuleNode& node, DirectX::XMFLOAT2 worldCenter, float dt);

	// 按场内坐标写入预览圆盘。画布还没创建时不做事。
	// center 是圆心，maxRadius 是最大半径，ringRadius 是当前环半径。
	// ringRadius <= 0 时只画圆盘和边缘。fill 是圆盘颜色，edge 是边缘和环的颜色。
	// fieldSide 是场边长，用来把场内坐标换成画布 UV。
	void SetPreviewLocal(
		DirectX::XMFLOAT2 center,
		float maxRadius,
		float ringRadius,
		DirectX::XMFLOAT4 fill,
		DirectX::XMFLOAT4 edge,
		float fieldSide = ModuleFieldCanvas::kDefaultFieldSide) noexcept
	{
		if (canvas_ != nullptr)
		{
			canvas_->SetPreviewLocal(center, maxRadius, ringRadius, fill, edge, fieldSide);
		}
	}

	void SetOrigin(DirectX::XMFLOAT3 origin) noexcept override;
	// 只改绘制 Scale；1 为战备全尺寸，0.5 为战斗缩小。
	void SetVisualScale(float scale) noexcept;
	[[nodiscard]] float GetVisualScale() const noexcept { return visualScale_; }

	void SubmitNodes() override;

	[[nodiscard]] bool ContainsCircle(DirectX::XMFLOAT2 worldCenter, float radius) const noexcept override;

	[[nodiscard]] DirectX::XMFLOAT2 ClampLocalForRadius(DirectX::XMFLOAT2 localPos, float hitRadius) const noexcept;

	[[nodiscard]] bool WouldOverlap(const IModuleNode& self, DirectX::XMFLOAT2 fieldLocal) const noexcept;

	[[nodiscard]] DropResult EvalDrop(const IModuleNode& node, DirectX::XMFLOAT2 worldPos, ZoneId from) const noexcept override;

protected:
	void InitZoneVisuals_(Graphics& gfx, Rgph::RenderGraph& rg) override;
	void SyncZoneTransforms_() override;
	void SubmitZoneBackground_() override;
	[[nodiscard]] DirectX::XMFLOAT2 ContentLocalToWorld_(DirectX::XMFLOAT2 local) const noexcept override;
	[[nodiscard]] float PickHitRadius_(const IModuleNode& node) const noexcept override;

private:
	std::vector<std::unique_ptr<IModuleNode>> nodes_;
	std::unique_ptr<ModuleFieldCanvas> canvas_;
	DirectX::XMFLOAT3 origin_{ 0.0f, 0.0f, 0.0f };
	float visualScale_{ 1.0f };
	// 当前预览对应的 Node 编号。0 表示没有预览。不保存 Node 指针。
	std::uint32_t previewInstanceId_{ 0 };
	// 当前预览环的半径，场内单位。从命中半径扩到最大半径后重新开始。
	float previewRingRadius_{ 0.0f };

	void ApplyDisplayScale_() noexcept;
	[[nodiscard]] float DisplayScale_() const noexcept;
	[[nodiscard]] DirectX::XMFLOAT2 WorldToLocal_(DirectX::XMFLOAT2 world) const noexcept;
	// 按这颗 Node 的半径和速度推进环，并把圆盘写到 localCenter。
	void AdvancePreview_(const IModuleNode& node, DirectX::XMFLOAT2 localCenter, float dt);
};