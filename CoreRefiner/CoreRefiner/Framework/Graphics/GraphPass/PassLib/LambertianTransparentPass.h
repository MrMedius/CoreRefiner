#pragma once
#include "RenderQueuePass.h"
#include "Sink.h"
#include "Source.h"
#include "Stencil.h"
#include "Blender.h"
#include "Camera.h"
#include "DepthStencil.h"
#include "ShadowCameraCbuf.h"
#include "ShadowSampler.h"
#include "Sampler.h"

namespace Rgph
{
    class LambertianTransparentPass : public RenderQueuePass
    {
    public:
        LambertianTransparentPass(Graphics& gfx, std::string name)
            :
            RenderQueuePass(std::move(name)),
            pShadowCBuf{ std::make_shared<Bind::ShadowCameraCbuf>(gfx) }
        {
            using namespace Bind;

            AddBind(pShadowCBuf);

            RegisterSink(DirectBufferSink<RenderTarget>::Make("renderTarget", renderTarget));
            RegisterSink(DirectBufferSink<DepthStencil>::Make("depthStencil", depthStencil));
            // 点光源立方体深度图。来自 pointShadow.map，贴图自己绑到像素 t5。
            AddBindSink<Bind::Bindable>("pointShadow");
            // 平行光深度图。贴图自己的槽是像素 t4。
            AddBindSink<Bind::Bindable>("dirShadowMap");

            AddBind(std::make_shared<Bind::ShadowSampler>(gfx));
            AddBind(std::make_shared<Bind::Sampler>(gfx, Bind::Sampler::Type::Anisotropic, false, 2));

            RegisterSource(DirectBufferSource<RenderTarget>::Make("renderTarget", renderTarget));
            RegisterSource(DirectBufferSource<DepthStencil>::Make("depthStencil", depthStencil));

            // pStencil 只读深度、不写深度。pBlender 是 Alpha 混合。
            // BindAll 只做一次。每个物体绘制前再绑回来，盖掉上一个物体换上的加法混合。
            pStencil = Stencil::Resolve(gfx, Stencil::Mode::DepthOnly);
            pBlender = Blender::Resolve(gfx, true);
            AddBind(pStencil);
            AddBind(pBlender);
        }

        void BindMainCamera(const Camera& cam) noexcept
        {
            pMainCamera = &cam;
        }
        void BindShadowCamera(const Camera& cam) noexcept
        {
            pShadowCBuf->SetCamera(&cam);
        }

        void Execute(Graphics& gfx) const noxnd override
        {
            assert(pMainCamera);
            pShadowCBuf->Update(gfx);
            pMainCamera->BindToGraphics(gfx);
            BindAll(gfx);
            for (const auto& job : jobs)
            {
                pStencil->Bind(gfx);
                pBlender->Bind(gfx);
                job.Execute(gfx);
            }
        }

    private:
        std::shared_ptr<Bind::ShadowCameraCbuf> pShadowCBuf;
        // 半透明物体用的深度模板。比较深度，不写入。每个物体绘制前绑回。
        std::shared_ptr<Bind::Stencil> pStencil;
        // 半透明物体用的混合。true 是 Alpha。每个物体绘制前绑回。
        std::shared_ptr<Bind::Blender> pBlender;
        const Camera* pMainCamera = nullptr;
    };
}
