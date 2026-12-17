#include "SceneDirector.h"

void SceneDirector::Adopt(SceneId id, std::unique_ptr<IScene> scene)
{
	if (id >= SceneId::Count || scene == nullptr)
	{
		return;
	}
	auto& slot = bases_[static_cast<std::size_t>(id)];
	if (slot != nullptr)
	{
		return;
	}
	slot = std::move(scene);
}

void SceneDirector::RequestScene(SceneId id)
{
	if (id >= SceneId::Count)
	{
		return;
	}
	// 游戏还没进过场景。这一次直接进入请求的场景，不经过加载页。
	if (current_ == SceneId::Count)
	{
		target_.reset();
		pending_ = id;
		ApplyPending_();
		return;
	}
	// 加载页本身不是目的地。记下的目标清掉，走满后就停在加载页。
	if (id == SceneId::Loading)
	{
		target_.reset();
		if (current_ == SceneId::Loading)
		{
			return;
		}
		pending_ = SceneId::Loading;
		return;
	}
	if (id == current_ && !pending_.has_value())
	{
		return;
	}
	target_ = id;
	// 已经在加载页。只改目标，不重新进入。
	if (current_ == SceneId::Loading)
	{
		return;
	}
	pending_ = SceneId::Loading;
}

void SceneDirector::Arrive()
{
	if (!target_.has_value())
	{
		return;
	}
	const SceneId next = *target_;
	target_.reset();
	if (next >= SceneId::Count || next == SceneId::Loading || next == current_)
	{
		return;
	}
	// 直接写下目标。ApplyPending_ 不会再把它改成加载页。
	pending_ = next;
}

void SceneDirector::Update(float dt)
{
	if (IScene* scene = Base_(current_))
	{
		scene->Update(dt);
	}
	ApplyPending_();
}

void SceneDirector::Submit()
{
	if (IScene* scene = Base_(current_))
	{
		scene->Submit();
	}
}

IScene* SceneDirector::Base_(SceneId id) noexcept
{
	if (id >= SceneId::Count)
	{
		return nullptr;
	}
	return bases_[static_cast<std::size_t>(id)].get();
}

void SceneDirector::ApplyPending_()
{
	if (!pending_.has_value())
	{
		return;
	}
	const SceneId next = *pending_;
	pending_.reset();
	if (next >= SceneId::Count)
	{
		return;
	}
	if (next == current_)
	{
		return;
	}

	if (IScene* leaving = Base_(current_))
	{
		leaving->OnLeave();
	}
	current_ = next;
	if (IScene* entering = Base_(current_))
	{
		entering->OnEnter();
	}
}
