#pragma once
#include "ObjectBase.h"
#include "IModuleNode.h"
#include "TitleNodeRecipe.h"

class TitleRefineFlash;

namespace Rgph
{
	class RenderGraph;
}

// 一颗漂浮球。玻璃球和图标挂在同一个变换上，分界线和旋转对齐。
class TitleNodeBall : public ObjectBase
{
public:
	TitleNodeBall(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag = Title_NodeBall);
	void OnEnable(void) override
	{
		partner_ = nullptr;
		flash_ = nullptr;
	}
	void Update(float dt) override;
	void Submit(void) override;
	// 入场还没进壳内。自由可以碰。吸入正在被镂空带走。炼成中停住。
	enum class Motion : unsigned char
	{
		Entering,
		Free,
		Sucked,
		Refining
	};

	// 玻璃球半径。图标半宽是它的 0.9 倍。
	void SetRadius(float radius) noexcept;
	[[nodiscard]] float GetRadius() const noexcept { return radius_; }
	// 每秒位移。这一步不判断碰撞。
	void SetVelocity(DirectX::XMFLOAT3 velocity) noexcept { velocity_ = velocity; }
	[[nodiscard]] DirectX::XMFLOAT3 GetVelocity() const noexcept { return velocity_; }
	// 只记下状态。撞实壁、吸入和炼成由自己切换。
	void SetMotion(Motion motion) noexcept { motion_ = motion; }
	[[nodiscard]] Motion GetMotion() const noexcept { return motion_; }
	[[nodiscard]] const TitleNodeRecipe::Id& GetId() const noexcept { return id_; }
	// 图标和玻璃球的左右颜色一起换，并记下身份。
	void Show(ModuleNodeLabel primary, ModuleNodeLabel material, bool fused);
	// 从当前镂空的外面放进来。shellYaw 是弧面绕 Y 的转角。整颗进到内半径以后才开始转弯。每次复用都要再调一次。
	void Launch(float shellYaw);

private:
	class Glass;
	class Icon;

	Glass* glass_{ nullptr };
	Icon* icon_{ nullptr };

	TitleNodeRecipe::Id id_{};
	// 没人设置时是自由、速度 0。Launch 会改成入场，并抽一条弯的飞行。
	Motion motion_{ Motion::Free };
	DirectX::XMFLOAT3 velocity_{ 0.0f, 0.0f, 0.0f };
	// 飞行方向。自转不改它。
	DirectX::XMFLOAT3 heading_{ 0.0f, 0.0f, -1.0f };
	float speed_{ 0.0f };
	// 沿 heading 的加速度，可正可负。
	float accel_{ 0.0f };
	// 方向绕这根轴转，轨迹才是弯的。进壳时才按当时的飞行方向摆正。
	DirectX::XMFLOAT3 turnAxis_{ 0.0f, 1.0f, 0.0f };
	float turnRate_{ 0.0f };
	// 转弯轴绕飞行方向转过的角。生成时抽好，进壳再用。
	float turnAround_{ 0.0f };
	// 只转玻璃和图标，单位弧度每秒。入场时先不转。
	DirectX::XMFLOAT3 spin_{ 0.0f, 0.0f, 0.0f };
	// 入场时贴着这扇窗。纬度，以及不含壳偏航的经度。
	float entryLat_{ 0.0f };
	float entryLon_{ 0.0f };
	// 读不到弧面时用生成那一帧的偏航。
	float launchYaw_{ 0.0f };
	// 被镂空带走后已经过的时间，以及开始缩小时的半径。
	float suckTime_{ 0.0f };
	float suckRadius_{ 0.0f };
	float radius_{ 3.0f };
	// 平面半宽是缩放的一半。1.8 倍半径时，半宽是半径的 0.9。
	static constexpr float kIconScale_{ 1.8f };

	// 从弧面读当前偏航。读不到就用生成时那一帧。
	[[nodiscard]] float ShellYaw_() const noexcept;
	// 整颗进壳之后，用刚飘进来的方向开始转弯。
	void BeginCruise_() noexcept;
	// 自由球碰到内壁：实壁弹回，镂空开始往外飘。
	void RespondToShell_() noexcept;
	// 去掉朝内的速度，记下开始缩小的半径。
	void BeginSuck_() noexcept;
	// 把当前速度写回飞行方向。下一帧弯轨迹才不会把反弹盖掉。
	void SyncCourse_() noexcept;
	// 炼成时从出发点收到光的中心。最亮时刚好到。
	void MoveToCenter_(float dt) noexcept;
	// 和别的自由球：地址较小的一颗处理这一对。能炼成就停住，不能就弹开。
	void BounceBalls_();
	// 两颗都改成炼成中，并在中点播放光。inner 是主体色，outer 是素材色。
	void BeginRefine_(TitleNodeBall* other, const TitleNodeRecipe::Id& id, DirectX::XMFLOAT4 inner, DirectX::XMFLOAT4 outer);
	// 峰值时放进池里的结果球。位置在中点，半径重新抽，速度按质量平均。
	void Appear(DirectX::XMFLOAT3 pos, DirectX::XMFLOAT3 velocity, const TitleNodeRecipe::Id& id);
	// 光过了上升段，或者光已经关掉，就关掉两颗旧球并留下结果球。返回 true 表示这一帧已经交出去了。
	bool PollPeak_();

	Graphics* gfx_{ nullptr };
	Rgph::RenderGraph* rg_{ nullptr };
	TitleNodeBall* partner_{ nullptr };
	TitleRefineFlash* flash_{ nullptr };
	DirectX::XMFLOAT3 resultPos_{ 0.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT3 resultVel_{ 0.0f, 0.0f, 0.0f };
	// 炼成开始时的位置。和 resultPos_ 一起插值。
	DirectX::XMFLOAT3 refineOrigin_{ 0.0f, 0.0f, 0.0f };
	float refineTime_{ 0.0f };
	TitleNodeRecipe::Id resultId_{};
};
