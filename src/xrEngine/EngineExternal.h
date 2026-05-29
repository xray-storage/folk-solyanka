#pragma once

enum class EEngineExternalUI 
{
	HQIcons,
	DisableCharacterInfo,
	DisableInventoryGrid,
	ShowLoadingStages,
	DisableMotionIcon,
	PdaRearrangeTabButtons,
	None
};

enum class EEngineExternalPhysical
{
	DeadBodyRagdoll,
	None
};

enum class EEngineExternalGame
{
	EnableThirst,
	EnableSleepiness,
	EnableAiDieInAnomaly,
	EnableNPCLookAtActor,
	EnableBlockSprintInReload,
	EnableAutoreload,
	EnableMonstersInventory,
	EnableWeaponInertion,
	EnableWeaponCollision,
	EnableActorStepWallmarks,
	DisableSprintWhileOverweight,
	EnableAlternateZoomFovCalc,
	EnableInventoryPistolSlot
};

enum class EEngineExternalRender
{
	DisableLoadScreenTips,
	None
};

enum class EEngineExternalEnvironment
{
	ReadSunConfig,
	None
};
 
class CEngineExternal final
{
public:
	CEngineExternal();
	~CEngineExternal();

	xr_string GetTitle() const;
	const char* GetPlayerHudOmfAdditional() const;
	const xr_vector<shared_str> StepWallmarksMaterials() const;
	const xr_string WallmarkLeft() const;
	const xr_string WallmarkRight() const;
	float GetWeaponIconScaling() const;
 
	Fvector4 GetTalkDof() const;
	float GetTalkFovScale() const;
	u32 GetFontAltasSize() const;
	float GetSprintFovFactor() const;

	xr_string_map<xr_string, xr_string> ShadersOptions;
 
private:
	CInifile* pOptions;
};

ENGINE_API CEngineExternal& EngineExternal();
