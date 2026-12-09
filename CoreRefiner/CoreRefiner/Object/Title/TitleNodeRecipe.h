#pragma once
#include "ModuleNodeLabel.h"
#include "NodeEvolveRecipes.h"

#include <cstddef>
#include <random>

// 开始页漂浮球的标签抽取和炼成判断。不放配方表。
// 进化直接调用 NodeEvolveRecipes::TryFind。合成只重复商店 CanFuse_ 里不看等级的三条。
namespace TitleNodeRecipe
{
	// 进化时 primary 是产物，fused 为假。合成时 primary 是主体（左），material 是素材（右），fused 为真。
	struct Id
	{
		ModuleNodeLabel primary{ ModuleNodeLabel::Count };
		ModuleNodeLabel material{ ModuleNodeLabel::Count };
		bool fused{ false };
	};

	// 基础标签。全集去掉进化产物、核心、合成和奥义。
	struct BasicPool
	{
		ModuleNodeLabel data[ModuleNodeLabelCount()]{};
		std::size_t count{ 0 };
	};

	// 和商店可刷表用同一套排除。商店那份在 cpp 里，这里不能调用。
	[[nodiscard]] inline constexpr BasicPool MakeBasicPool() noexcept
	{
		BasicPool out{};
		for (std::size_t i = 0; i < ModuleNodeLabelCount(); ++i)
		{
			const auto label = static_cast<ModuleNodeLabel>(i);
			if (LabelTableContains(kEvolveLabels, label)
				|| LabelTableContains(kCoreLabels, label)
				|| LabelTableContains(kFusionLabels, label)
				|| LabelTableContains(kUltraLabels, label))
			{
				continue;
			}
			out.data[out.count++] = label;
		}
		return out;
	}

	inline constexpr BasicPool kBasicPool = MakeBasicPool();

	[[nodiscard]] inline constexpr bool BasicPoolContains(ModuleNodeLabel label) noexcept
	{
		for (std::size_t i = 0; i < kBasicPool.count; ++i)
		{
			if (kBasicPool.data[i] == label)
			{
				return true;
			}
		}
		return false;
	}

	static_assert(kBasicPool.count > 0u);
	static_assert(BasicPoolContains(ModuleNodeLabel::Element_Yin));
	static_assert(BasicPoolContains(ModuleNodeLabel::Element_Yang));
	static_assert(BasicPoolContains(ModuleNodeLabel::Rule_Child));
	static_assert(BasicPoolContains(ModuleNodeLabel::Other_Repeat));
	static_assert(!BasicPoolContains(ModuleNodeLabel::Core_Ball));
	static_assert(!BasicPoolContains(ModuleNodeLabel::Fusion));
	static_assert(!BasicPoolContains(ModuleNodeLabel::Ultra));
	static_assert(!BasicPoolContains(ModuleNodeLabel::Rule_Revive));
	static_assert(!BasicPoolContains(ModuleNodeLabel::Element_GreaterYin));
	static_assert(!BasicPoolContains(ModuleNodeLabel::Element_LesserYang));
	static_assert(!BasicPoolContains(ModuleNodeLabel::Element_LesserYin));
	static_assert(!BasicPoolContains(ModuleNodeLabel::Element_GreaterYang));

	// 从基础池里抽一个。rng 由调用方持有。
	template<class Rng>
	[[nodiscard]] ModuleNodeLabel RandomBasicLabel(Rng& rng)
	{
		std::uniform_int_distribution<std::size_t> dist(0u, kBasicPool.count - 1u);
		return kBasicPool.data[dist(rng)];
	}

	// 都不是核心、都不是合成、标签不同。不看等级。
	[[nodiscard]] inline constexpr bool CanFuseLabels(
		ModuleNodeLabel subject,
		ModuleNodeLabel material) noexcept
	{
		if (subject >= ModuleNodeLabel::Count || material >= ModuleNodeLabel::Count)
		{
			return false;
		}
		const ModuleNodeKind subjectKind = KindOf(subject);
		const ModuleNodeKind materialKind = KindOf(material);
		if (subjectKind == ModuleNodeKind::Core || materialKind == ModuleNodeKind::Core)
		{
			return false;
		}
		if (subjectKind == ModuleNodeKind::Fusion || materialKind == ModuleNodeKind::Fusion)
		{
			return false;
		}
		return subject != material;
	}

	// 先进化，再合成。失败时不改 out。主体、素材的参数顺序和商店 TryEvolve_ 一样。
	[[nodiscard]] inline bool TryRefine(
		ModuleNodeLabel subject,
		ModuleNodeLabel material,
		Id& out) noexcept
	{
		if (subject >= ModuleNodeLabel::Count || material >= ModuleNodeLabel::Count)
		{
			return false;
		}
		ModuleNodeLabel product = ModuleNodeLabel::Count;
		if (NodeEvolveRecipes::TryFind(subject, material, product))
		{
			out.primary = product;
			out.material = product;
			out.fused = false;
			return true;
		}
		if (!CanFuseLabels(subject, material))
		{
			return false;
		}
		out.primary = subject;
		out.material = material;
		out.fused = true;
		return true;
	}
}
