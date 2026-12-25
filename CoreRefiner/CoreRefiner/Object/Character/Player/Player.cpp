#include "Player.h"
#include "EnemyBase.h"
#include "EnvironmentBase.h"
#include "ObjectCodex.h"
#include "Framework/Helpers/Mathematics/Collision3D.h"
#include "ColliderComponentBase.h"
#include "CapsuleColliderComponent.h"

#include "InputCodex.h"
#include "SoundCodex.h"
#include "GameStatsCodex.h"
#include "Framework/Helpers/Mathematics/XMath.h"

static void Normalize2D(float& x, float& z) noexcept
{
	float len2 = x * x + z * z;
	if (len2 <= 0.000001f) return;
	float invLen = 1.0f / sqrtf(len2);
	x *= invLen;
	z *= invLen;
}

void Player::Update(float dt)
{
	BuildInputSnapshot();

	// 変更前の座標を格納
	auto Position = GetPosition();
	PositionOld = Position;
	// 攻撃範囲の更新

	// 状態遷移
	// FSM update
	FSM->Update(dt);

	// 重力
	if (!OnFloor) 
		MoveVelocity.y -= GetGravity() * dt;

	MoveVelocity.x -= MoveVelocity.x * GetMoveFriction();
	MoveVelocity.z -= MoveVelocity.z * GetMoveFriction();

	// 移動
	{
		Transform(MoveVelocity.x, MoveVelocity.y, MoveVelocity.z);
	}

	if (pCollider_ != nullptr)
	{
		pCollider_->SyncFromOwner();
	}
	MapItemCollide();

	ObjectBase::Update(dt);
}

// Capsule resolve via contact normal from TrySeparate (floor stick + skin).
void Player::MapItemCollide(void)
{
	auto* selfCol = pCollider_ != nullptr ? pCollider_ : GetComponent<ColliderComponentBase>();
	if (selfCol == nullptr || !selfCol->IsEnabled())
	{
		return;
	}

	using namespace PlayerCapsuleTuning;

	// Apply depenetration along contact normal; floor contacts clear downward speed.
	// n Unit contact normal (points out of the other body toward this capsule).
	// depth Penetration along n (>= 0). Exact touch (0) still gets skin.
	// true when this contact is a floor (supports OnFloor).
	auto applyContact = [this, selfCol](DirectX::XMFLOAT3 n, float depth) -> bool
	{
		const bool isFloor = n.y > kFloorNormalY;
		// Contact-based: always keep a skin gap along the contact normal (including depth == 0).
		const float push = (std::max)(depth, 0.0f) + kSkin;

		SetPosition(V(GetPosition()) + V(n) * push);
		selfCol->SyncFromOwner();

		if (isFloor)
		{
			if (MoveVelocity.y < 0.0f)
			{
				MoveVelocity.y = 0.0f;
			}
		}
		else
		{
			const float vn = Dot(V(MoveVelocity), V(n));
			if (vn < 0.0f)
			{
				MoveVelocity = (V(MoveVelocity) - V(n) * vn).ToFloat3();
			}
		}
		return isFloor;
	};

	bool grounded = false;

	/*------------------------------------------------------------------------------
	   MapEnvironment — contact normal from Capsule↔Box separation
	------------------------------------------------------------------------------*/
	std::vector<EnvironmentBase*> mapEnvironment;
	for (auto tag : { environment_Field })
	{
		auto found = ObjectCodex::FindActiveObjectsByTag<EnvironmentBase>(tag);
		mapEnvironment.reserve(mapEnvironment.size() + found.size());
		mapEnvironment.insert(mapEnvironment.end(), found.begin(), found.end());
	}

	for (auto* e : mapEnvironment)
	{
		auto* eCol = e->GetComponent<ColliderComponentBase>();
		if (eCol == nullptr || !eCol->IsEnabled())
		{
			continue;
		}
		if (!CollisionSystem::IsOverlap(selfCol->GetVolume(), eCol->GetVolume()))
		{
			continue;
		}

		e->OnCollide(this);

		DirectX::XMFLOAT3 n{};
		float depth = 0.0f;
		if (CollisionSystem::TrySeparate(selfCol->GetVolume(), eCol->GetVolume(), n, depth))
		{
			if (applyContact(n, depth))
			{
				grounded = true;
			}
		}
	}

	// Floor probe: after skin we may leave overlap; step down to re-acquire floor contact.
	if (!grounded)
	{
		auto p = GetPosition();
		const float yRestore = p.y;
		p.y -= kFloorProbe;
		SetPosition(p);
		selfCol->SyncFromOwner();

		bool probeHit = false;
		for (auto* e : mapEnvironment)
		{
			auto* eCol = e->GetComponent<ColliderComponentBase>();
			if (eCol == nullptr || !eCol->IsEnabled())
			{
				continue;
			}
			if (!CollisionSystem::IsOverlap(selfCol->GetVolume(), eCol->GetVolume()))
			{
				continue;
			}

			DirectX::XMFLOAT3 n{};
			float depth = 0.0f;
			if (CollisionSystem::TrySeparate(selfCol->GetVolume(), eCol->GetVolume(), n, depth) &&
				n.y > kFloorNormalY)
			{
				applyContact(n, depth);
				grounded = true;
				probeHit = true;
				break;
			}
		}

		if (!probeHit)
		{
			p.y = yRestore;
			SetPosition(p);
			selfCol->SyncFromOwner();
		}
	}

	OnFloor = grounded;

	/*------------------------------------------------------------------------------
	   角色 — 不挪玩家；每个重叠敌人 ShoveXZ（两轮，含叠堆）。
	------------------------------------------------------------------------------*/
	constexpr float kShoveSkin = 0.02f;
	std::vector<EnemyBase*> mapEnemies;
	for (auto tag : kCharacterTags)
	{
		auto found = ObjectCodex::FindActiveObjectsByTag<EnemyBase>(tag);
		mapEnemies.reserve(mapEnemies.size() + found.size());
		mapEnemies.insert(mapEnemies.end(), found.begin(), found.end());
	}

	constexpr int kShovePasses = 2;
	for (int pass = 0; pass < kShovePasses; ++pass)
	{
		for (auto* enemy : mapEnemies)
		{
			auto* cCol = enemy->GetComponent<ColliderComponentBase>();
			if (this->GetIsDeath() || enemy->GetIsDeath() ||
				cCol == nullptr || !cCol->IsEnabled())
			{
				continue;
			}
			if (!CollisionSystem::IsOverlap(selfCol->GetVolume(), cCol->GetVolume()))
			{
				continue;
			}

			DirectX::XMFLOAT3 n{};
			float depth = 0.0f;
			if (!CollisionSystem::TrySeparate(selfCol->GetVolume(), cCol->GetVolume(), n, depth))
			{
				continue;
			}

			// MTV 把玩家推出敌人；推开敌人用水平反方向。竖直叠压时改用「敌人 − 玩家」。
			XMFLOAT3 shove{ -n.x, 0.0f, -n.z };
			if (!NormalizeXZ(shove))
			{
				const auto ep = enemy->GetPosition();
				const auto pp = GetPosition();
				shove.x = ep.x - pp.x;
				shove.z = ep.z - pp.z;
				if (!NormalizeXZ(shove))
				{
					continue;
				}
			}
			const float push = (std::max)(depth, 0.0f) + kShoveSkin;
			enemy->ShoveXZ(shove.x * push, shove.z * push);
		}
	}

	// 胶囊离开场地后，上面的重叠判断会失败。这里再限制一次，避免掉出地图。
	auto* field = ObjectCodex::FindFirstActiveObjectByTag<EnvironmentBase>(environment_Field);
	if (field == nullptr)
	{
		return;
	}
	auto* fieldCol = field->GetComponent<ColliderComponentBase>();
	if (fieldCol == nullptr || !fieldCol->IsEnabled() ||
		fieldCol->GetCollideType() != Collider3D::CollideType::Box)
	{
		return;
	}

	const auto fieldPos = field->GetPosition();
	const auto fieldHalf = fieldCol->GetCollisionSize();
	// 场地顶面。胶囊底面低于这里就拉回去。
	const float fieldTop = fieldPos.y + fieldHalf.y;
	// 胶囊中心相对玩家位置的高度。底面在中心再往下半个总高。
	const float capsuleCenterY = GetPosition().y + kCenterOffsetY;
	const float capsuleBottom = capsuleCenterY - kTotalHeight * 0.5f;
	// 中心允许到达的水平范围。再往外，胶囊会超出场地边缘。
	const float minX = fieldPos.x - fieldHalf.x + kRadius;
	const float maxX = fieldPos.x + fieldHalf.x - kRadius;
	const float minZ = fieldPos.z - fieldHalf.z + kRadius;
	const float maxZ = fieldPos.z + fieldHalf.z - kRadius;

	auto pos = GetPosition();
	bool moved = false;

	// 只在掉到地面以下时拉回。高于地面时保持当前高度。
	if (capsuleBottom < fieldTop)
	{
		pos.y = fieldTop - kCenterOffsetY + kTotalHeight * 0.5f + kSkin;
		if (MoveVelocity.y < 0.0f)
		{
			MoveVelocity.y = 0.0f;
		}
		OnFloor = true;
		moved = true;
	}

	if (minX <= maxX)
	{
		if (pos.x < minX)
		{
			pos.x = minX;
			if (MoveVelocity.x < 0.0f)
			{
				MoveVelocity.x = 0.0f;
			}
			moved = true;
		}
		else if (pos.x > maxX)
		{
			pos.x = maxX;
			if (MoveVelocity.x > 0.0f)
			{
				MoveVelocity.x = 0.0f;
			}
			moved = true;
		}
	}
	if (minZ <= maxZ)
	{
		if (pos.z < minZ)
		{
			pos.z = minZ;
			if (MoveVelocity.z < 0.0f)
			{
				MoveVelocity.z = 0.0f;
			}
			moved = true;
		}
		else if (pos.z > maxZ)
		{
			pos.z = maxZ;
			if (MoveVelocity.z > 0.0f)
			{
				MoveVelocity.z = 0.0f;
			}
			moved = true;
		}
	}

	if (moved)
	{
		SetPosition(pos);
		selfCol->SyncFromOwner();
	}
}

void Player::Submit(void)
{
	if (pCollider_ != nullptr)
	{
		pCollider_->SetDebugDraw(!IsDeath);
	}
	if (hitFlash_.Hidden())
	{
		return;
	}
	ObjectBase::Submit();
}

void Player::BeginHurtIFrames()
{
	hitFlash_.Begin();
}

void Player::TickHurtIFrames(float dt)
{
	hitFlash_.Tick(dt);
	if (GetHpCurrent() <= 0.0f)
	{
		SetIsDeath(true);
		SetIsGameOver(true);
		return;
	}
	if (!hitFlash_.IsRunning())
	{
		SetIsHurt(false);
	}
}

void Player::EndHurtIFrames()
{
	hitFlash_.Clear();
}

void Player::DoMove(float ratio)
{
	if (inputSnap.moveHeld)
	{
		float dx = inputSnap.moveX;
		float dz = inputSnap.moveZ;

		float angle = atan2f(dx, dz);
		CalculateMoveVelocity(sinf(angle) * GetMoveAccel() * ratio, 0.0f, cosf(angle) * GetMoveAccel() * ratio);
	}
}

bool Player::AttackCollide(float damage, XMFLOAT3 repel)
{
	std::vector<EnemyBase*> enemies;
	for (auto tag : {
		character_Enemy_T,
		}) {
		// プレイヤーを攻撃できる全ての敵を探す
		auto found = ObjectCodex::FindActiveObjectsByTag<EnemyBase>(tag);
		// 全ての敵を整理する
		enemies.reserve(enemies.size() + found.size());
		enemies.insert(enemies.end(), found.begin(), found.end());
	}

	return false;
}

void Player::AttackCameraShake(int frames, float minRange, float maxRange)
{
	pCamera->SetScreenShake(frames, minRange, maxRange);
}

void Player::SetupTransitions(void)
{
	// Hurt 优先于移动/攻击，否则碰撞伤害进不了受击。
	FSM->AddTransition(PLAYER_STATE[PLAYER_IDLE], PLAYER_STATE[PLAYER_HURT], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return player->IsHurt;
		});
	FSM->AddTransition(PLAYER_STATE[PLAYER_MOVE], PLAYER_STATE[PLAYER_HURT], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return player->IsHurt;
		});
	FSM->AddTransition(PLAYER_STATE[PLAYER_ATTACK], PLAYER_STATE[PLAYER_HURT], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return player->IsHurt;
		});

	// 状態の遷移条件を増加する
	// PLAYER_IDLE → PLAYER_MOVE
	FSM->AddTransition(PLAYER_STATE[PLAYER_IDLE], PLAYER_STATE[PLAYER_MOVE], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);	// 入った対象をPlayerになる
		return player->Input().moveHeld;
		});

	// PLAYER_IDLE → PLAYER_ATTACK
	FSM->AddTransition(PLAYER_STATE[PLAYER_IDLE], PLAYER_STATE[PLAYER_ATTACK], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return player->IsAttack;
		});

	// PLAYER_MOVE → PLAYER_IDLE
	FSM->AddTransition(PLAYER_STATE[PLAYER_MOVE], PLAYER_STATE[PLAYER_IDLE], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return !player->Input().moveHeld;
		});

	// PLAYER_MOVE → PLAYER_ATTACK
	FSM->AddTransition(PLAYER_STATE[PLAYER_MOVE], PLAYER_STATE[PLAYER_ATTACK], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return player->IsAttack;
		});

	// PLAYER_ATTACK → PLAYER_IDLE
	FSM->AddTransition(PLAYER_STATE[PLAYER_ATTACK], PLAYER_STATE[PLAYER_IDLE], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return !player->IsAttack;
		});

	// PLAYER_HURT → PLAYER_DEATH
	FSM->AddTransition(PLAYER_STATE[PLAYER_HURT], PLAYER_STATE[PLAYER_DEATH], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return player->IsDeath;
		});

	// PLAYER_HURT → PLAYER_ATTACK
	FSM->AddTransition(PLAYER_STATE[PLAYER_HURT], PLAYER_STATE[PLAYER_ATTACK], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return player->IsAttack && !player->IsDeath;
		});

	// PLAYER_HURT → PLAYER_MOVE
	FSM->AddTransition(PLAYER_STATE[PLAYER_HURT], PLAYER_STATE[PLAYER_MOVE], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return !player->IsHurt && !player->IsDeath && player->Input().moveHeld;
		});

	// PLAYER_HURT → PLAYER_IDLE
	FSM->AddTransition(PLAYER_STATE[PLAYER_HURT], PLAYER_STATE[PLAYER_IDLE], [](CharacterBase* owner) {
		auto player = static_cast<Player*>(owner);
		return !player->IsHurt && !player->IsDeath && !player->Input().moveHeld;
		});
}

void Player::BuildInputSnapshot()
{
	auto& input = InputCodex::Get();

	inputSnap.ClearOneShots();
	inputSnap.padIndex = boundPadIndex;

	// -----------------------
	// Move
	float mx = 0.0f;
	float mz = 0.0f;
	// keyboard WASD
	if (input.KeyPressed(KK_A)) mx -= 1.0f;
	if (input.KeyPressed(KK_D)) mx += 1.0f;
	if (input.KeyPressed(KK_W)) mz += 1.0f;
	if (input.KeyPressed(KK_S)) mz -= 1.0f;
	// gamepad left stick
	if (boundPadIndex >= 0 && input.PadConnected(boundPadIndex))
	{
		mx += input.GP_LeftX(boundPadIndex);
		mz += input.GP_LeftY(boundPadIndex);
	}
	// gamepad cross key
	if (input.GP_Pressed(boundPadIndex, Gamepad::GP_DPAD_LEFT))  mx -= 1.0f;
	if (input.GP_Pressed(boundPadIndex, Gamepad::GP_DPAD_RIGHT)) mx += 1.0f;
	if (input.GP_Pressed(boundPadIndex, Gamepad::GP_DPAD_UP))	 mz += 1.0f;
	if (input.GP_Pressed(boundPadIndex, Gamepad::GP_DPAD_DOWN))  mz -= 1.0f;
	// deadzone
	const float moveEps = 0.15f;
	if (fabsf(mx) < moveEps) mx = 0.0f;
	if (fabsf(mz) < moveEps) mz = 0.0f;
	Normalize2D(mx, mz);
	inputSnap.moveX = mx;
	inputSnap.moveZ = mz;
	inputSnap.moveHeld = (mx != 0.0f || mz != 0.0f);

	// -----------------------
	// attack: MouseLeft || J || Pad X
	inputSnap.attack =
		input.MouseLeftTriggered() ||
		input.KeyTriggered(KK_J) ||
		(boundPadIndex >= 0 && input.PadConnected(boundPadIndex) && input.GP_Triggered(boundPadIndex, Gamepad::GP_X));
}


/*------------------------------------------------------------------------------
   Player_IdleState
------------------------------------------------------------------------------*/
void Player_IdleState::OnEnter(Player* owner)
{
}

void Player_IdleState::Update(Player* owner,  float dt)
{
	// 遷移判断
	const auto& in = owner->Input();
	if (in.attack)	owner->SetIsAttack(true);
}


/*------------------------------------------------------------------------------
   Player_MoveState
------------------------------------------------------------------------------*/
void Player_MoveState::OnEnter(Player* owner)
{
}

void Player_MoveState::Update(Player* owner, float dt)
{
	// 遷移判断
	const auto& in = owner->Input();
	if (in.attack)	owner->SetIsAttack(true);

	// 移動
	owner->DoMove(1.0f);
}


/*------------------------------------------------------------------------------
   Player_AttackState
------------------------------------------------------------------------------*/
void Player_AttackState::OnEnter(Player* owner)
{
}

void Player_AttackState::OnExit(Player* owner)
{
}

void Player_AttackState::Update(Player* owner, float dt)
{
	owner->SetIsAttack(false);
}


/*------------------------------------------------------------------------------
   Player_HurtState
------------------------------------------------------------------------------*/
void Player_HurtState::OnEnter(Player* owner)
{
	owner->BeginHurtIFrames();
	SoundCodex::Get().PlaySE(SndPath::SE_Player_Hurt);
	InputCodex::Get().GP_SetVibrationPulse(owner->boundPadIndex, 0.8f, 0.8f, 30);
}

void Player_HurtState::OnExit(Player* owner)
{
	owner->SetIsHurt(false);
	owner->EndHurtIFrames();
}

void Player_HurtState::Update(Player* owner, float dt)
{
	owner->TickHurtIFrames(dt);
	const auto& in = owner->Input();
	if (in.attack)
	{
		owner->SetIsAttack(true);
	}
	owner->DoMove(1.0f);
}


/*------------------------------------------------------------------------------
   Player_DeathState
------------------------------------------------------------------------------*/
void Player_DeathState::OnEnter(Player* owner)
{
	owner->SetIsDeath(true);
	owner->SetIsGameOver(true);
	owner->EndHurtIFrames();
	if (auto* col = owner->GetComponent<ColliderComponentBase>())
	{
		col->SetEnabled(false);
	}
}

void Player_DeathState::Update(Player* owner, float dt)
{
	// 終わったら何がする…
}