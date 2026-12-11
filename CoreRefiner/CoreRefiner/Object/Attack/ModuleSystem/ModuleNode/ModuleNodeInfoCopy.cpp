#include "ModuleNodeInfoCopy.h"

#include "GameStatsCodex.h"
#include "IModuleNode.h"
#include "ModuleNodes.h"
#include "Util.h"
#include "json.hpp"

#include <array>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace
{
	using json = nlohmann::json;

	bool g_loaded{ false };

	using LabelTable = std::unordered_map<std::size_t, ModuleNodeInfoEntry>;
	std::array<LabelTable, LanguageCount()> g_tables{};

	using NameTable = std::unordered_map<std::size_t, std::string>;
	std::array<NameTable, LanguageCount()> g_kindTables{};
	std::array<NameTable, LanguageCount()> g_statTables{};

	[[nodiscard]] const ModuleNodeInfoEntry& BakedDefault_()
	{
		static const ModuleNodeInfoEntry kDefault{
			"Unknown Module",
			"No localized copy is available for this node.",
			{},
			{}
		};
		return kDefault;
	}

	[[nodiscard]] std::optional<ModuleNodeLabel> ParseModuleNodeLabel_(std::string_view name) noexcept
	{
		// ————————————————————————————————————————————————————
		// Kind —— Core
		// ————————————————————————————————————————————————————
		if (name == "Core_Ball")				{ return ModuleNodeLabel::Core_Ball; }
		// ————————————————————————————————————————————————————
		// Kind —— Spawn
		// ————————————————————————————————————————————————————
		if (name == "Spawn_Ball")				{ return ModuleNodeLabel::Spawn_Ball; }
		// ————————————————————————————————————————————————————
		// Kind —— Attribute
		// ————————————————————————————————————————————————————
		if (name == "Attribute_LifetimeRate")	{ return ModuleNodeLabel::Attribute_LifetimeRate; }
		if (name == "Attribute_SpeedRate")		{ return ModuleNodeLabel::Attribute_SpeedRate; }
		if (name == "Attribute_SizeRate")		{ return ModuleNodeLabel::Attribute_SizeRate; }
		if (name == "Attribute_DamageRate")		{ return ModuleNodeLabel::Attribute_DamageRate; }
		// ————————————————————————————————————————————————————
		// Kind —— Rule
		// ————————————————————————————————————————————————————
		if (name == "Rule_Orbit")				{ return ModuleNodeLabel::Rule_Orbit; }
		if (name == "Rule_Return")				{ return ModuleNodeLabel::Rule_Return; }
		if (name == "Rule_Child")				{ return ModuleNodeLabel::Rule_Child; }
		if (name == "Rule_Revive")				{ return ModuleNodeLabel::Rule_Revive; }
		// ————————————————————————————————————————————————————
		// Kind —— Element
		// ————————————————————————————————————————————————————
		if (name == "Element_Yin")				{ return ModuleNodeLabel::Element_Yin; }
		if (name == "Element_Yang")				{ return ModuleNodeLabel::Element_Yang; }
		if (name == "Element_GreaterYin")		{ return ModuleNodeLabel::Element_GreaterYin; }
		if (name == "Element_LesserYang")		{ return ModuleNodeLabel::Element_LesserYang; }
		if (name == "Element_LesserYin")		{ return ModuleNodeLabel::Element_LesserYin; }
		if (name == "Element_GreaterYang")		{ return ModuleNodeLabel::Element_GreaterYang; }
		// ————————————————————————————————————————————————————
		// Kind —— Passive
		// ————————————————————————————————————————————————————
		if (name == "Passive_DamageFix")		{ return ModuleNodeLabel::Passive_DamageFix; }
		// ————————————————————————————————————————————————————
		// Kind —— Other
		// ————————————————————————————————————————————————————
		if (name == "Other_Repeat")				{ return ModuleNodeLabel::Other_Repeat; }
		// ————————————————————————————————————————————————————
		// Kind —— Fusion
		// ————————————————————————————————————————————————————
		if (name == "Fusion")					{ return ModuleNodeLabel::Fusion; }
		// ————————————————————————————————————————————————————
		// Kind —— Ultra
		// ————————————————————————————————————————————————————
		if (name == "Ultra")					{ return ModuleNodeLabel::Ultra; }
		// ————————————————————————————————————————————————————
		return std::nullopt;
	}

	[[nodiscard]] std::optional<ModuleNodeKind> ParseModuleNodeKind_(std::string_view name) noexcept
	{
		if (name == "Core")		{ return ModuleNodeKind::Core; }
		if (name == "Spawn")		{ return ModuleNodeKind::Spawn; }
		if (name == "Attribute")	{ return ModuleNodeKind::Attribute; }
		if (name == "Rule")		{ return ModuleNodeKind::Rule; }
		if (name == "Element")	{ return ModuleNodeKind::Element; }
		if (name == "Passive")	{ return ModuleNodeKind::Passive; }
		if (name == "Other")		{ return ModuleNodeKind::Other; }
		if (name == "Fusion")	{ return ModuleNodeKind::Fusion; }
		if (name == "Ultra")	{ return ModuleNodeKind::Ultra; }
		return std::nullopt;
	}

	[[nodiscard]] std::optional<ModuleNodeStat> ParseModuleNodeStat_(std::string_view name) noexcept
	{
		if (name == "node_radius")	{ return ModuleNodeStat::NodeRadius; }
		if (name == "cooldown")		{ return ModuleNodeStat::Cooldown; }
		if (name == "expand_radius")	{ return ModuleNodeStat::ExpandRadius; }
		if (name == "expand_speed")	{ return ModuleNodeStat::ExpandSpeed; }
		if (name == "lifetime_rate")	{ return ModuleNodeStat::LifetimeRate; }
		if (name == "speed_rate")		{ return ModuleNodeStat::SpeedRate; }
		if (name == "size_rate")		{ return ModuleNodeStat::SizeRate; }
		if (name == "damage_rate")	{ return ModuleNodeStat::DamageRate; }
		if (name == "damage_fix")		{ return ModuleNodeStat::DamageFix; }
		if (name == "repeat_count")	{ return ModuleNodeStat::RepeatCount; }
		if (name == "yin_mark_count")	{ return ModuleNodeStat::YinMarkCount; }
		if (name == "yang_mark_count")	{ return ModuleNodeStat::YangMarkCount; }
		if (name == "yin_execute_rate")	{ return ModuleNodeStat::YinExecuteRate; }
		if (name == "yin_damage_rate")	{ return ModuleNodeStat::YinDamageRate; }
		return std::nullopt;
	}

	[[nodiscard]] const char* KindKey_(ModuleNodeKind kind) noexcept
	{
		switch (kind)
		{
		case ModuleNodeKind::Core:		return "Core";
		case ModuleNodeKind::Spawn:		return "Spawn";
		case ModuleNodeKind::Attribute:	return "Attribute";
		case ModuleNodeKind::Rule:		return "Rule";
		case ModuleNodeKind::Element:	return "Element";
		case ModuleNodeKind::Passive:	return "Passive";
		case ModuleNodeKind::Other:		return "Other";
		case ModuleNodeKind::Fusion:	return "Fusion";
		case ModuleNodeKind::Ultra:		return "Ultra";
		case ModuleNodeKind::Count:		return "";
		}
		return "";
	}

	[[nodiscard]] const char* StatKey_(ModuleNodeStat stat) noexcept
	{
		switch (stat)
		{
		case ModuleNodeStat::NodeRadius:	return "node_radius";
		case ModuleNodeStat::Cooldown:		return "cooldown";
		case ModuleNodeStat::ExpandRadius:	return "expand_radius";
		case ModuleNodeStat::ExpandSpeed:	return "expand_speed";
		case ModuleNodeStat::LifetimeRate:	return "lifetime_rate";
		case ModuleNodeStat::SpeedRate:		return "speed_rate";
		case ModuleNodeStat::SizeRate:		return "size_rate";
		case ModuleNodeStat::DamageRate:	return "damage_rate";
		case ModuleNodeStat::DamageFix:		return "damage_fix";
		case ModuleNodeStat::RepeatCount:	return "repeat_count";
		case ModuleNodeStat::YinMarkCount:	return "yin_mark_count";
		case ModuleNodeStat::YangMarkCount:	return "yang_mark_count";
		case ModuleNodeStat::YinExecuteRate:	return "yin_execute_rate";
		case ModuleNodeStat::YinDamageRate:		return "yin_damage_rate";
		case ModuleNodeStat::Count:			return "";
		}
		return "";
	}

	void LoadKindTable_(NameTable& table, const json& obj)
	{
		for (auto it = obj.begin(); it != obj.end(); ++it)
		{
			if (!it.value().is_string())
			{
				continue;
			}
			const auto kindOpt = ParseModuleNodeKind_(it.key());
			if (!kindOpt.has_value())
			{
				continue;
			}
			table[ToIndex(*kindOpt)] = it.value().get<std::string>();
		}
	}

	void LoadStatTable_(NameTable& table, const json& obj)
	{
		for (auto it = obj.begin(); it != obj.end(); ++it)
		{
			if (!it.value().is_string())
			{
				continue;
			}
			const auto statOpt = ParseModuleNodeStat_(it.key());
			if (!statOpt.has_value())
			{
				continue;
			}
			table[static_cast<std::size_t>(*statOpt)] = it.value().get<std::string>();
		}
	}

	[[nodiscard]] std::string ResolveName_(
		const std::array<NameTable, LanguageCount()>& tables,
		std::size_t index,
		const char* fallback)
	{
		const Language order[] = {
			GameStatsCodex::GetLanguage(),
			Language::En,
			Language::Zh,
		};
		for (Language lang : order)
		{
			const NameTable& table = tables[ToIndex(lang)];
			const auto it = table.find(index);
			if (it != table.end() && !it->second.empty())
			{
				return it->second;
			}
		}
		return fallback != nullptr ? std::string{ fallback } : std::string{};
	}

	[[nodiscard]] DWRITE_FONT_WEIGHT ParseWeight_(std::string_view w) noexcept
	{
		if (w == "bold" || w == "Bold")
		{
			return DWRITE_FONT_WEIGHT_BOLD;
		}
		if (w == "light" || w == "Light")
		{
			return DWRITE_FONT_WEIGHT_LIGHT;
		}
		if (w == "medium" || w == "Medium")
		{
			return DWRITE_FONT_WEIGHT_MEDIUM;
		}
		if (w == "semiBold" || w == "semibold" || w == "SemiBold")
		{
			return DWRITE_FONT_WEIGHT_SEMI_BOLD;
		}
		return DWRITE_FONT_WEIGHT_NORMAL;
	}

	[[nodiscard]] ModuleNodeInfoEntry ParseEntry_(const json& j)
	{
		ModuleNodeInfoEntry entry{};
		if (j.contains("title") && j["title"].is_string())
		{
			entry.title = j["title"].get<std::string>();
		}
		if (j.contains("body") && j["body"].is_string())
		{
			entry.body = j["body"].get<std::string>();
		}
		if (j.contains("spans") && j["spans"].is_array())
		{
			for (const json& s : j["spans"])
			{
				if (!s.is_object())
				{
					continue;
				}
				Text::Span span{};
				span.start = s.value("start", 0u);
				span.length = s.value("length", 0u);
				// 写了颜色就用这一段自己的颜色。没写的留给 ApplyKindColor_ 填种类色。
				if (s.contains("r") || s.contains("g") || s.contains("b") || s.contains("a"))
				{
					const unsigned char r = static_cast<unsigned char>(s.value("r", 255));
					const unsigned char g = static_cast<unsigned char>(s.value("g", 255));
					const unsigned char b = static_cast<unsigned char>(s.value("b", 255));
					const unsigned char a = static_cast<unsigned char>(s.value("a", 255));
					span.color = Color{ r, g, b, a };
				}
				if (s.contains("weight") && s["weight"].is_string())
				{
					span.weight = ParseWeight_(s["weight"].get<std::string>());
				}
				if (s.contains("underline") && s["underline"].is_boolean())
				{
					span.underline = s["underline"].get<bool>();
				}
				entry.spans.push_back(std::move(span));
			}
		}
		return entry;
	}

	// 说明书没写颜色的标题段，用这个标签的种类色。融合的填充色是透明的，不填。
	void ApplyKindColor_(ModuleNodeInfoEntry& entry, ModuleNodeLabel label)
	{
		const ModuleNodeKind kind = KindOf(label);
		const std::size_t index = ToIndex(kind);
		if (index >= ModuleNodeKindCount())
		{
			return;
		}
		const Color color = ModuleNodeKindFill::kFill[index];
		if (color.GetA() == 0u)
		{
			return;
		}
		for (Text::Span& span : entry.spans)
		{
			if (!span.color.has_value())
			{
				span.color = color;
			}
		}
	}

	[[nodiscard]] const ModuleNodeInfoEntry* TryGet_(
		Language lang,
		ModuleNodeLabel label) noexcept
	{
		if (label == ModuleNodeLabel::Count)
		{
			return nullptr;
		}
		const LabelTable& table = g_tables[ToIndex(lang)];
		const auto it = table.find(ToIndex(label));
		if (it == table.end())
		{
			return nullptr;
		}
		return &it->second;
	}
}

const char* ToModuleNodeLabelName(ModuleNodeLabel label) noexcept
{
	switch (label)
	{
	// ————————————————————————————————————————————————————
	// Kind —— Core
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Core_Ball:				return "Core_Ball";
	// ————————————————————————————————————————————————————
	// Kind —— Spawn
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Spawn_Ball:				return "Spawn_Ball";
	// ————————————————————————————————————————————————————
	// Kind —— Attribute
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Attribute_LifetimeRate:	return "Attribute_LifetimeRate";
	case ModuleNodeLabel::Attribute_SpeedRate:		return "Attribute_SpeedRate";
	case ModuleNodeLabel::Attribute_SizeRate:		return "Attribute_SizeRate";
	case ModuleNodeLabel::Attribute_DamageRate:		return "Attribute_DamageRate";
	// ————————————————————————————————————————————————————
	// Kind —— Rule
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Rule_Orbit:				return "Rule_Orbit";
	case ModuleNodeLabel::Rule_Return:				return "Rule_Return";
	case ModuleNodeLabel::Rule_Child:				return "Rule_Child";
	case ModuleNodeLabel::Rule_Revive:				return "Rule_Revive";
	// ————————————————————————————————————————————————————
	// Kind —— Element
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Element_Yin:				return "Element_Yin";
	case ModuleNodeLabel::Element_Yang:				return "Element_Yang";
	case ModuleNodeLabel::Element_GreaterYin:		return "Element_GreaterYin";
	case ModuleNodeLabel::Element_LesserYang:		return "Element_LesserYang";
	case ModuleNodeLabel::Element_LesserYin:		return "Element_LesserYin";
	case ModuleNodeLabel::Element_GreaterYang:		return "Element_GreaterYang";
	// ————————————————————————————————————————————————————
	// Kind —— Passive
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Passive_DamageFix:		return "Passive_DamageFix";
	// ————————————————————————————————————————————————————
	// Kind —— Other
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Other_Repeat:				return "Other_Repeat";
	// ————————————————————————————————————————————————————
	// Kind —— Fusion
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Fusion:					return "Fusion";
	// ————————————————————————————————————————————————————
	// Kind —— Ultra
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Ultra:					return "Ultra";
	// ————————————————————————————————————————————————————
	case ModuleNodeLabel::Count:					return "";
	}
	return "";
}

bool LoadModuleNodeInfoCopy(const std::filesystem::path& path)
{
	for (auto& table : g_tables)
	{
		table.clear();
	}
	for (auto& table : g_kindTables)
	{
		table.clear();
	}
	for (auto& table : g_statTables)
	{
		table.clear();
	}
	g_loaded = false;

	json top;
	if (!ReadCopyJson(path, top))
	{
		return false;
	}

	bool any = false;
	ForEachLanguageObject(top, [&](Language lang, const json& langObj)
	{
		LabelTable& table = g_tables[ToIndex(lang)];
		NameTable& kinds = g_kindTables[ToIndex(lang)];
		NameTable& stats = g_statTables[ToIndex(lang)];
		for (auto lit = langObj.begin(); lit != langObj.end(); ++lit)
		{
			if (lit.key() == "kinds" && lit.value().is_object())
			{
				LoadKindTable_(kinds, lit.value());
				continue;
			}
			if (lit.key() == "stats" && lit.value().is_object())
			{
				LoadStatTable_(stats, lit.value());
				continue;
			}
			const auto labelOpt = ParseModuleNodeLabel_(lit.key());
			if (!labelOpt.has_value() || !lit.value().is_object())
			{
				continue;
			}
			ModuleNodeInfoEntry entry = ParseEntry_(lit.value());
			ApplyKindColor_(entry, *labelOpt);
			table[ToIndex(*labelOpt)] = std::move(entry);
			any = true;
		}
	});

	g_loaded = any;
	return any;
}

bool LoadModuleNodeInfoCopy()
{
	if (g_loaded)
	{
		return true;
	}
	return TryLoadCopyWithFallback("asset/Text/ModuleNodeInfoCopy.json", static_cast<bool(*)(const std::filesystem::path&)>(&LoadModuleNodeInfoCopy));
}

bool IsModuleNodeInfoCopyLoaded() noexcept
{
	return g_loaded;
}

const ModuleNodeInfoEntry& GetModuleNodeInfoCopy(ModuleNodeLabel label)
{
	const Language order[] = {
		GameStatsCodex::GetLanguage(),
		Language::En,
		Language::Zh,
	};

	for (Language lang : order)
	{
		if (const ModuleNodeInfoEntry* e = TryGet_(lang, label))
		{
			return *e;
		}
	}
	return BakedDefault_();
}

std::string GetKindCopy(ModuleNodeKind kind)
{
	if (kind == ModuleNodeKind::Count)
	{
		return {};
	}
	return ResolveName_(g_kindTables, ToIndex(kind), KindKey_(kind));
}

std::string GetStatCopy(ModuleNodeStat stat)
{
	if (stat == ModuleNodeStat::Count)
	{
		return {};
	}
	return ResolveName_(g_statTables, static_cast<std::size_t>(stat), StatKey_(stat));
}

namespace
{
	// 只搬落在 title 里的 span（当前 JSON 都是标题加粗）。
	void AppendTitleSpans_(std::vector<Text::Span>& out, const ModuleNodeInfoEntry& entry, UINT32 titleOffset)
	{
		const UINT32 titleUnits = static_cast<UINT32>(Utf16CodeUnitCount(entry.title));
		for (const Text::Span& sp : entry.spans)
		{
			if (sp.length == 0u)
			{
				continue;
			}
			if (sp.start + sp.length > titleUnits)
			{
				continue;
			}
			Text::Span shifted = sp;
			shifted.start += titleOffset;
			out.push_back(shifted);
		}
	}
}

ModuleNodeInfoEntry ComposeModuleNodeInfoCopy(const IModuleNode& node)
{
	if (node.GetKind() == ModuleNodeKind::Ultra)
	{
		const auto& ultra = static_cast<const ModuleNode_Ultra&>(node);
		ModuleNodeInfoEntry out{};
		out.title = ultra.GetName();
		return out;
	}

	if (node.GetKind() != ModuleNodeKind::Fusion)
	{
		return GetModuleNodeInfoCopy(node.GetModuleNodeLabel());
	}

	const auto& fusion = static_cast<const ModuleNode_Fusion&>(node);
	const IModuleNode* primary = fusion.GetPrimary();
	const IModuleNode* material = fusion.GetMaterial();
	if (primary == nullptr || material == nullptr)
	{
		return GetModuleNodeInfoCopy(ModuleNodeLabel::Fusion);
	}

	const ModuleNodeInfoEntry primaryCopy = ComposeModuleNodeInfoCopy(*primary);
	const ModuleNodeInfoEntry materialCopy = ComposeModuleNodeInfoCopy(*material);

	ModuleNodeInfoEntry out{};
	out.title = primaryCopy.title + " & " + materialCopy.title;
	const std::string primaryBody = primaryCopy.JoinedBody();
	const std::string materialBody = materialCopy.JoinedBody();
	if (!primaryBody.empty())
	{
		out.bodies.push_back(primaryBody);
	}
	if (!materialBody.empty())
	{
		out.bodies.push_back(materialBody);
	}

	const UINT32 materialTitleAt = static_cast<UINT32>(Utf16CodeUnitCount(primaryCopy.title) + Utf16CodeUnitCount(" & "));
	AppendTitleSpans_(out.spans, primaryCopy, 0u);
	AppendTitleSpans_(out.spans, materialCopy, materialTitleAt);
	return out;
}