#pragma once
#include "EnemyBase.h"
#include "Enemy_T_Shape.h"
#include "VisualComponent.h"
#include "BoxColliderComponent.h"
#include "Channels.h"

class Enemy_T_ChaseState;
class Enemy_T_AttackState;
class Enemy_T_HurtState;
class Enemy_T_DeathState;

class Enemy_T : public EnemyBase
{
public:
	// 函数体在四个状态类之后。AddState 收进 unique_ptr 时，状态类必须已经定义完。
	Enemy_T(Graphics& gfx, Rgph::RenderGraph& rg, XMFLOAT3 position, Object_Type_Tag tag = character_Enemy_T);
	void OnEnable(void) override
	{
		EnemyBase::OnEnable();
		FSM->ChangeState(ENEMY_STATE[ENEMY_CHASE]);
	};
	void Update(float dt) override;
	void Submit(void) override;
	int GetKillScore() const noexcept override { return 40; }

	void DropCoin();
	Enemy_T_Shape* GetVisual() noexcept
	{
		return pVisual_ != nullptr ? pVisual_->GetDrawableAs<Enemy_T_Shape>() : nullptr;
	}
private:
	void SetupTransitions(void) override;
private:
	std::unique_ptr<StateMachine<Enemy_T>> FSM;
	VisualComponent* pVisual_{ nullptr };
	BoxColliderComponent* pCollider_{ nullptr };
	Graphics* gfx_{ nullptr };
	Rgph::RenderGraph* rg_{ nullptr };
};


/*------------------------------------------------------------------------------
   Enemy_T_ChaseState
------------------------------------------------------------------------------*/
class Enemy_T_ChaseState : public State<Enemy_T>
{
public:
	void OnEnter(Enemy_T* owner) override;
	void OnExit(Enemy_T* owner) override {};
	void Update(Enemy_T* owner, float dt) override;
	std::string GetName() const override { return ENEMY_STATE[ENEMY_CHASE]; }
private:
};

/*------------------------------------------------------------------------------
   Enemy_T_AttackState
------------------------------------------------------------------------------*/
class Enemy_T_AttackState : public State<Enemy_T>
{
public:
	void OnEnter(Enemy_T* owner) override;
	void OnExit(Enemy_T* owner) override;
	void Update(Enemy_T* owner, float dt) override;
	std::string GetName() const override { return ENEMY_STATE[ENEMY_ATTACK]; }
private:
};

/*------------------------------------------------------------------------------
   Enemy_T_HurtState
------------------------------------------------------------------------------*/
class Enemy_T_HurtState : public State<Enemy_T>
{
public:
	void OnEnter(Enemy_T* owner) override;
	void OnExit(Enemy_T* owner) override;
	void Update(Enemy_T* owner, float dt) override;
	std::string GetName() const override { return ENEMY_STATE[ENEMY_HURT]; }
private:
};

/*------------------------------------------------------------------------------
   Enemy_T_DeathState
------------------------------------------------------------------------------*/
class Enemy_T_DeathState : public State<Enemy_T>
{
public:
	void OnEnter(Enemy_T* owner) override;
	void OnExit(Enemy_T* owner) override {};
	void Update(Enemy_T* owner, float dt) override;
	std::string GetName() const override { return ENEMY_STATE[ENEMY_DEATH]; }
private:
};

// 状态类都已完整，这里才能把它们放进状态机。
inline Enemy_T::Enemy_T(Graphics& gfx, Rgph::RenderGraph& rg, XMFLOAT3 position, Object_Type_Tag tag)
	:
	EnemyBase(tag),
	gfx_(&gfx),
	rg_(&rg)
{
	// parameters init
	SetPosition(position);
	SetSize({ 2.0f, 2.0f, 2.0f });
	SetHpMax(3.0f);
	ResetHpCurrent();
	// 每秒加速度。追击时由 IntegrateMove_ 乘 dt 加到速度上。
	SetMoveAccel(36.0f);

	// graphics init — VisualComponent owns the Drawable
	{
		auto shape = std::make_unique<Enemy_T_Shape>(gfx, GetSize());
		shape->LinkTechniques(rg);
		pVisual_ = AddComponent<VisualComponent>(
			std::move(shape), Chan::main | Chan::shadow, true);
		// 记下身体外形。太阴秒杀时黑球按这只模型做副本。
		SetBodyDrawable(pVisual_->GetDrawable());
	}

	// collision: Box + yaw axis sync
	pCollider_ = AddComponent<BoxColliderComponent>(
		ColliderSyncMode::FollowCenterAxisYFromRotation);
	pCollider_->SetCollisionSize(GetSize());
	pCollider_->SetEnabled(true);
	// Red Box wire — contrasts Player cyan Capsule / Ball green Sphere
	pCollider_->LinkDebugWire(gfx, rg, XMFLOAT3{ 1.0f, 0.0f, 0.0f }, "wireEnemyBox");

	// FSM state init
	FSM = std::make_unique<StateMachine<Enemy_T>>(this);
	FSM->AddState(ENEMY_STATE[ENEMY_CHASE], std::make_unique<Enemy_T_ChaseState>());
	FSM->AddState(ENEMY_STATE[ENEMY_ATTACK], std::make_unique<Enemy_T_AttackState>());
	FSM->AddState(ENEMY_STATE[ENEMY_HURT], std::make_unique<Enemy_T_HurtState>());
	FSM->AddState(ENEMY_STATE[ENEMY_DEATH], std::make_unique<Enemy_T_DeathState>());

	// FSM state transitions init
	SetupTransitions();
	// init the state
	FSM->ChangeState(ENEMY_STATE[ENEMY_CHASE]);
}