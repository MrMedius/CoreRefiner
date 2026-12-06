#pragma once
#include "IScene.h"
#include "CameraContainer.h"
#include "Field.h"
#include "Enemy_T_Shape.h"
#include "Player_Shape.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

class Ball;
class ExecuteSphere;
class RingYang;
class RingYin;
class RingLesserYang;
class Ember;
class Fireball;
class Solar;
class Pillar;

class SceneDirector;
class Window;

namespace Rgph
{
	class GameRenderGraph;
}

// 不进战斗的着色器预览。球停在原点，镜头和战斗一样用 F2 自由看。
class PreviewScene : public IScene
{
public:
	PreviewScene(Window& wnd, SceneDirector& director, Rgph::GameRenderGraph& gameRG);
	~PreviewScene() override;

	PreviewScene(const PreviewScene&) = delete;
	PreviewScene& operator=(const PreviewScene&) = delete;

	void OnEnter() override;
	void OnLeave() override;
	void Update(float dt) override;
	void Submit() override;

private:
	// dt 是这一帧的秒数。没借到的灯会再借一次，然后把三盏灯绕场地转一圈。
	void UpdateTestLights_(float dt) noexcept;
	Window& wnd_;
	// 场景切换。Esc 用它回到标题。
	SceneDirector& director_;
	// 和战斗共用的局内渲染图。Attack 着色器画在这张图上。
	Rgph::GameRenderGraph& gameRG_;
	// 和战斗同一套摄像机。主摄像机看原点，Observer 给 F2 自由移动。
	CameraContainer cameras_;
	// 停在原点的测试球。不调用 Update，所以不飞行、不计寿命。
	std::unique_ptr<Ball> ball_;
	// 右侧的阴环。播完会再放一次。
	std::unique_ptr<RingYin> yin_;
	// 左侧的阳攻击环。播完会再放一次。
	std::unique_ptr<RingYang> yang_;
	// 前方的黑球。播完会再放一次。
	std::unique_ptr<ExecuteSphere> sphere_;
	// 给黑球当来源的测试外形。不提交，不进战斗。
	std::unique_ptr<Enemy_T_Shape> victimSource_;
	// 前方黑球的少阳环。播完会再放一次。
	std::unique_ptr<RingLesserYang> lesserYang_;
	// 前方黑球的少阴火焰。播完会再放一次。
	std::unique_ptr<Ember> ember_;
	// 前方黑球的少阴火球。播完会再放一次。
	std::unique_ptr<Fireball> fireball_;
	// 身后的太阳。漩涡蓄力时白火焰变大，然后向上飞出画面，飞完再放一次。
	std::unique_ptr<Solar> solar_;
	// 太阳右侧的白光柱。落到固定点后收窄，播完再放一次。
	std::unique_ptr<Pillar> pillar_;
	// 和战斗同一块半透明场地。影子落在它上面。
	std::unique_ptr<Field> field_;
	// 三盏测试灯在登记处的编号。空表示还没借到。离开预览就清空。
	std::array<std::optional<std::uint32_t>, 3> testLights_{};
	// 手动调试的那一盏。只借出，Update 不写它的数值。
	std::optional<std::uint32_t> freeLight_{};
	// 绕圈相位，弧度。三盏灯彼此相隔 120 度。
	float testLightAngle_{ 0.0f };
	// 预览用的玩家头和身体。只有网格，不进战斗。
	std::unique_ptr<Player_Head> previewHead_;
	std::unique_ptr<Player_Body> previewBody_;
	// 三只敌人方块。只有网格，不追击、不碰撞。
	std::array<std::unique_ptr<Enemy_T_Shape>, 3> previewEnemies_{};
};
