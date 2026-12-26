#pragma once

struct StatMod
{
	float base{ 0.0f };
	float add{ 0.0f };
	float rate{ 1.0f };
	float fix{ 0.0f };

	[[nodiscard]] float Final() const noexcept
	{
		return (base + add) * rate + fix;
	}

	void ResetMods() noexcept
	{
		add = 0.0f;
		rate = 1.0f;
		fix = 0.0f;
	}
};

struct CharacterStats
{
	StatMod hpMax;
	StatMod moveAccel;
	// 重力，每秒速度每秒减少 60。离地时再乘这一帧的秒数。
	StatMod gravity{ 60.0f, 0.0f, 1.0f, 0.0f };
	// 水平摩擦，每秒去掉速度的这个比例。60 帧时乘 dt 后仍大约去掉 10%。
	StatMod moveFriction{ 6.0f, 0.0f, 1.0f, 0.0f };

	void ResetMods() noexcept
	{
		hpMax.ResetMods();
		moveAccel.ResetMods();
		gravity.ResetMods();
		moveFriction.ResetMods();
	}
};

struct AttackStats
{
	StatMod damage{ 1.0f, 0.0f, 1.0f, 0.0f };
	StatMod size{ 1.0f, 0.0f, 1.0f, 0.0f };
	StatMod speed{ 0.1f, 0.0f, 1.0f, 0.0f };
	StatMod lifetime{ 2.0f, 0.0f, 1.0f, 0.0f };

	void ResetMods() noexcept
	{
		damage.ResetMods();
		size.ResetMods();
		speed.ResetMods();
		lifetime.ResetMods();
	}
};
