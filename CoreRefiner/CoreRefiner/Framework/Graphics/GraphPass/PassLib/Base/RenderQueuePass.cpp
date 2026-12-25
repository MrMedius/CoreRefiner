#include "RenderQueuePass.h"

namespace Rgph
{
	void RenderQueuePass::Accept(Job job) noexcept
	{
		jobs.push_back(job);
	}

	void RenderQueuePass::Execute(Graphics& gfx) const noxnd
	{
		BindAll(gfx);

		for (const auto& j : jobs)
		{
			// 默认 SkipJob 返回 false。后面的剔除只改这个判断，不改入队。
			if (SkipJob(j))
			{
				continue;
			}
			j.Execute(gfx);
		}
	}

	bool RenderQueuePass::SkipJob(const Job& job) const noexcept
	{
		(void)job;
		return false;
	}

	void RenderQueuePass::Reset() noxnd
	{
		jobs.clear();
	}

	const std::vector<Job>& RenderQueuePass::GetJobs() const noexcept
	{
		return jobs;
	}
}