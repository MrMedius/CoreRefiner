#pragma once
enum class SceneId : unsigned char
{
	Title,
	Game,
	Result,
	Loading,
	Preview,
	Count
};

class IScene
{
public:
	virtual ~IScene() = default;

	virtual void OnEnter() {}
	virtual void OnLeave() {}
	virtual void Update(float dt) = 0;
	virtual void Submit() = 0;
	virtual int PrepareCount() const { return 0; }
	virtual void PrepareStep(int index) { (void)index; }
};