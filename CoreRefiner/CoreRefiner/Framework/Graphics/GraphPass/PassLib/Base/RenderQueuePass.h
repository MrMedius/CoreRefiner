#pragma once
#include "BindingPass.h"
#include "Job.h"
#include <vector>
#include "Sink.h"
#include "Source.h"

namespace Rgph
{
	class RenderQueuePass : public BindingPass
	{
	public:
		using BindingPass::BindingPass;
		// 把任务排进这一帧的队列。剔除不在这里做。
		void Accept(Job job) noexcept;
		void Execute(Graphics& gfx) const noxnd override;
		void Reset() noxnd override;
		// 这一帧已经入队的任务。深度预通道复用它们，外形不用再登记一次。
		[[nodiscard]] const std::vector<Job>& GetJobs() const noexcept;
	protected:
		// job 是即将绘制的任务。返回 true 时 Execute 跳过它。默认 false，全部照常绘制。
		// 后面的视锥和遮挡在派生 Pass 里重写这个判断。
		[[nodiscard]] virtual bool SkipJob(const Job& job) const noexcept;
		// 这一帧收下的绘制任务。Reset 时清空。
		std::vector<Job> jobs;
	};
}