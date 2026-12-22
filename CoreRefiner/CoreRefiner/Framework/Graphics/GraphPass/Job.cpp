#include "Job.h"
#include "Step.h"
#include "Drawable.h"

namespace Rgph
{
	Job::Job(const Step* pStep, const Drawable* pDrawable)
		:
		pDrawable{ pDrawable },
		pStep{ pStep }
	{}

	const Drawable* Job::GetDrawable() const noexcept
	{
		return pDrawable;
	}

	void Job::Execute(Graphics& gfx) const noxnd
	{
		pDrawable->Bind(gfx);
		pStep->Bind(gfx);

		if (pDrawable->IsInstanced())
		{
			const UINT instanceCount = pDrawable->GetInstanceCount();
			if (instanceCount > 0u)
			{
				gfx.DrawIndexedInstanced(pDrawable->GetIndexCount(), instanceCount);
			}
		}
		else if (const auto& ovr = pStep->GetDrawOverride())
			gfx.DrawIndexed(ovr->count, ovr->startIndex, ovr->baseVertex);
		else
			gfx.DrawIndexed(pDrawable->GetIndexCount());
	}
}