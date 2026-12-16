#pragma once

#include "IScene.h"

#include <array>
#include <memory>
#include <optional>

class SceneDirector
{
public:
	SceneDirector() = default;
	~SceneDirector() = default;

	SceneDirector(const SceneDirector&) = delete;
	SceneDirector& operator=(const SceneDirector&) = delete;

	void Adopt(SceneId id, std::unique_ptr<IScene> scene);

	// 请求进入 id。打开游戏时直接进入。其它时候先进入加载页，id 记成加载结束后的目标。
	void RequestScene(SceneId id);
	// 加载页走满后调用。进入事先记下的目标，不再转回加载页。没有目标时留在加载页。
	void Arrive();
	// 加载页走完后要进入的场景。还没有目标时是空。
	[[nodiscard]] std::optional<SceneId> Target() const noexcept { return target_; }
	// 按编号取出已经放进导演的场景。没有则是空。
	[[nodiscard]] IScene* Find(SceneId id) noexcept { return Base_(id); }

	void Update(float dt);
	void Submit();

	[[nodiscard]] SceneId GetCurrent() const noexcept { return current_; }

private:
	[[nodiscard]] IScene* Base_(SceneId id) noexcept;
	void ApplyPending_();

	std::array<std::unique_ptr<IScene>, static_cast<std::size_t>(SceneId::Count)> bases_{};

	// 正在显示的场景。构造时是 Count，表示游戏还没打开到任何一个场景。
	SceneId current_{ SceneId::Count };
	// 这一帧结束后要切过去的场景。加载页和真正的目标都走这里。
	std::optional<SceneId> pending_{};
	// 加载页走完后要进入的场景。打开游戏时不用。直接请求加载页时清空。
	std::optional<SceneId> target_{};
};
