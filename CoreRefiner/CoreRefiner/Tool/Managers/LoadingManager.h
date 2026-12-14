#pragma once

// 加载页上画出来的东西。不创建壳，只转动并提交已经存在的标题壳。
// 进度条以后也放在这里。镜头和灯留在 LoadingScene。
class LoadingManager
{
public:
	// 从当前壳的偏航接着转，避免进入加载页时跳回 0。
	void SyncYawFromShells() noexcept;
	// 按标题的转速更新壳的偏航。
	void Update(float dt);
	// 提交活动的壳。不提交标题字、提示和球。
	void Submit();

private:
	// 把 yaw_ 写到没有父物体的活动壳上。
	void TurnShells_() noexcept;

	// 壳当前的偏航，单位弧度。
	float yaw_{ 0.0f };
};
