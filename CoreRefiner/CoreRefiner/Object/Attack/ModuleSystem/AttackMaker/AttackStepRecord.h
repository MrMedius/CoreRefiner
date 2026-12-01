#pragma once

#include "ModuleNodeLabel.h"

#include <DirectXMath.h>

// 一条可重放的装配 Step 快照（label + 少量参数）。
// a/b/c/d/flag 含义随 label 变化；A1 只保存，不重放。
struct AttackStepRecord
{
	ModuleNodeLabel label{ ModuleNodeLabel::Count };
	float a{ 0.0f };
	float b{ 0.0f };
	float c{ 0.0f };
	float d{ 0.0f };
	bool flag{ false };
};

namespace AttackStepRecordMake
{
	// ————————————————————————————————————————————————————
	// Kind —— Core
	// ————————————————————————————————————————————————————
	// Core_Ball：a/b/c = 缩放，flag = 碰撞开关。
	inline AttackStepRecord CoreBall(DirectX::XMFLOAT3 scale, bool enableCollider) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Core_Ball;
		r.a = scale.x;
		r.b = scale.y;
		r.c = scale.z;
		r.flag = enableCollider;
		return r;
	}

	// ————————————————————————————————————————————————————
	// Kind —— Spawn
	// ————————————————————————————————————————————————————
	// Spawn_Ball：a/b/c = 缩放，flag = 碰撞开关。
	inline AttackStepRecord SpawnBall(DirectX::XMFLOAT3 scale, bool enableCollider) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Spawn_Ball;
		r.a = scale.x;
		r.b = scale.y;
		r.c = scale.z;
		r.flag = enableCollider;
		return r;
	}

	// ————————————————————————————————————————————————————
	// Kind —— Attribute
	// ————————————————————————————————————————————————————
	// Attribute_LifetimeRate：a = 加算到 lifetime.rate。
	inline AttackStepRecord LifetimeRate(float lifetimeRate) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Attribute_LifetimeRate;
		r.a = lifetimeRate;
		return r;
	}

	// Attribute_SpeedRate：a = 倍率。
	inline AttackStepRecord SpeedRate(float speedRate) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Attribute_SpeedRate;
		r.a = speedRate;
		return r;
	}

	// Attribute_SizeRate：a = 加算。
	inline AttackStepRecord SizeRate(float sizeRate) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Attribute_SizeRate;
		r.a = sizeRate;
		return r;
	}

	// Attribute_DamageRate：a = 加算。
	inline AttackStepRecord DamageRate(float damageRate) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Attribute_DamageRate;
		r.a = damageRate;
		return r;
	}

	// ————————————————————————————————————————————————————
	// Kind —— Rule
	// ————————————————————————————————————————————————————
	// Rule_Orbit：a = 半径，b = 相位。
	inline AttackStepRecord Orbit(float radius, float phase) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Rule_Orbit;
		r.a = radius;
		r.b = phase;
		return r;
	}

	// Rule_Return：无参数。
	inline AttackStepRecord Return() noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Rule_Return;
		return r;
	}

	// Rule_Child：无参数。
	inline AttackStepRecord Child() noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Rule_Child;
		return r;
	}

	// Rule_Revive：无参数。
	inline AttackStepRecord Revive() noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Rule_Revive;
		return r;
	}

	// ————————————————————————————————————————————————————
	// Kind —— Element
	// ————————————————————————————————————————————————————
	// Element_Yin：a = 这次加上的标记数，b = 每触发一次的隐藏伤害。
	inline AttackStepRecord ElementYin(float markCount, float extraDamage) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Element_Yin;
		r.a = markCount;
		r.b = extraDamage;
		return r;
	}

	// Element_Yang：a = 这次加上的标记数，b = 每触发一次的范围伤害，c = 水平半径。
	inline AttackStepRecord ElementYang(float markCount, float areaDamage, float radius) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Element_Yang;
		r.a = markCount;
		r.b = areaDamage;
		r.c = radius;
		return r;
	}

	// Element_GreaterYin：a = 这次加上的标记数，b = 秒杀倍率。不消耗标记。
	inline AttackStepRecord ElementGreaterYin(float markCount, float executeRate) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Element_GreaterYin;
		r.a = markCount;
		r.b = executeRate;
		return r;
	}

	// Element_LesserYang：a = 每次给予的标记数，b = 每次爆发的固定伤害，c = 水平半径。满 10 个消耗一轮。
	inline AttackStepRecord ElementLesserYang(float markCount, float areaDamage, float radius) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Element_LesserYang;
		r.a = markCount;
		r.b = areaDamage;
		r.c = radius;
		return r;
	}

	// Element_GreaterYang：a = 这次加上的阳标记个数，b = 画面内每个敌人扣的固定伤害。满 10 个消耗一轮。
	inline AttackStepRecord ElementGreaterYang(float markCount, float areaDamage) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Element_GreaterYang;
		r.a = markCount;
		r.b = areaDamage;
		return r;
	}

	// Element_LesserYin：a = 每次给予的标记数，b = 额外伤害倍率，c = 吸收的水平半径。这一步只加标记，不消耗。
	inline AttackStepRecord ElementLesserYin(float markCount, float damageRate, float radius) noexcept
	{
		AttackStepRecord r{};
		r.label = ModuleNodeLabel::Element_LesserYin;
		r.a = markCount;
		r.b = damageRate;
		r.c = radius;
		return r;
	}

	// ————————————————————————————————————————————————————
	// Kind —— Passive
	// ————————————————————————————————————————————————————
	
	// ————————————————————————————————————————————————————
	// Kind —— Other
	// ————————————————————————————————————————————————————
	
	// ————————————————————————————————————————————————————
	// Kind —— Fusion
	// ————————————————————————————————————————————————————
}