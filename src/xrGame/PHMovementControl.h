#pragma once

#include "../xrphysics/physicsexternalcommon.h"
#include "../xrphysics/mathutils.h"
#include "../xrphysics/movementboxdynamicactivate.h"

namespace ALife { enum EHitType; }
namespace DetailPathManager { struct STravelPathPoint; }

class CPHAICharacter;
class CPHSimpleCharacter;
class CPHSynchronize;
class ICollisionDamageInfo;
class IElevatorState;
struct CPHCaptureBoneCallback;
class CPhysicsShellHolder;
class IPhysicsShellHolder;
class CPHCapture;
class IPHCapture;
class CPHCharacter;
class IPhysicsElement;

/*
==============================================================================
  C P H M o v e m e n t C o n t r o l
------------------------------------------------------------------------------
  Главный «контроллер» физического перемещения персонажей / объектов.
  Разбит на тематические блоки: enums, создание‑уничтожение, физика,
  позиционирование, столкновения, прыжки, путь, захват, служебные.
==============================================================================
*/
class CPHMovementControl : public IPHMovementControl
{
    // ────────────────────────────── enums ──────────────────────────────────
public:
    enum JumpType { jtStrait, jtCurved, jtHigh };
    enum EEnvironment { peOnGround, peAtWall, peInAir };
    enum CharacterType { actor, ai };

    // ────────────────────── ctor / dtor ────────────────────────────────────
    explicit CPHMovementControl(CObject* parent);
    ~CPHMovementControl();

    // Упущеное GPT
    void                SetPLastMaterialIDX(u16* p);

    void				SetBox(DWORD id, const Fbox& BB) { boxes[id].set(BB); aabb.set(BB); }
    const Fbox* Boxes() { return boxes; }
    const Fbox& Box() { return aabb; }
    CPHCharacter* character() { return m_character; };
    float				GetContactSpeed() { return fContactSpeed; }



    // ──────────────── создание / уничтожение персонажа ────────────────────
    void AllocateCharacterObject(CharacterType type);
    void DeleteCharacterObject();
    void CreateCharacter();
    void DestroyCharacter();
    bool CharacterExist() const;
    void EnableCharacter();
    void DisableCharacter();
    bool IsCharacterEnabled();
    void SetNonInteractive(bool v);
    void Freeze();                       // ⚡
    void UnFreeze();                     // ⚡

    // ─────────────────────── физика и масса ───────────────────────────────
    void SetMass(float M);
    float GetMass() const { return fMass; };
    void SetCrashSpeeds(float min, float max);
    void SetAirControlParam(float param) { fAirControlParam = param; };
    void SetActorRestrictorRadius(ERestrictionType rt, float r);
    void SetRestrictionType(ERestrictionType rt);
    void SetActorMovable(bool v);
    void SetForcedPhysicsControl(bool v);
    bool ForcedPhysicsControl() const;
    bool PhysicsOnlyMode() const;        // ⚡
    void SetApplyGravity(BOOL flag);
    void SetFrictionFactor(float f);
    float GetFrictionFactor() const;
    void MulFrictionFactor(float f);

    // ────────────── позиция / скорость / управление ───────────────────────
    void  SetVelocity(float x, float y, float z) { SetVelocity(Fvector().set(x, y, z)); }
    void  SetVelocity(const Fvector& v) { vVelocity.set(v); SetCharacterVelocity(v); }
    const Fvector& GetVelocity() { return vVelocity; }

    void  SetCharacterVelocity(const Fvector& v);
    void  GetCharacterVelocity(Fvector& out) const;
    float GetVelocityMagnitude() { return vVelocity.magnitude(); }
    float GetVelocityActual() { return fActualVelocity; }

    float GetXZVelocityActual() { return dXZMag(vVelocity); }
    float GetActVelProj(const Fvector& dir) { return vVelocity.dotproduct(dir); }
    float GetActVelInGoingDir() { float r = GetActVelProj(GetPathDir()); return r > 0.f ? r : 0.f; }
    float GetXZActVelInGoingDir();

    void GetSmoothedVelocity(Fvector& v);
    void SetPosition(const Fvector& P);
    void GetPosition(Fvector& P) const;
    void GetCharacterPosition(Fvector& P) const;
    void InterpolatePosition(Fvector& P) const;
    bool TryPosition(Fvector& pos);
    void AddControlVel(const Fvector& vel);
    void SetVelocityLimit(float val);
    float VelocityLimit() const;
    void VirtualMoveTo(const Fvector& in_pos, Fvector& out_pos);   // ⚡
    void UpdateObjectBox(CPHCharacter* ach);                       // ⚡
    void CalcMaximumVelocity(Fvector&, Fvector&, float) {}         // ⚡ stub
    void CalcMaximumVelocity(float&, float, float) {}            // ⚡ stub

    // ────────────── окружение / столкновение ──────────────────────────────
    EEnvironment		Environment() { return eEnvironment; }
    EEnvironment		OldEnvironment() { return eOldEnvironment; }
    void SetEnvironment(int env, int old_env);
    void GroundNormal(Fvector& norm);
    void CollisionEnable(BOOL enable);

    void ActivateBox(DWORD id, BOOL Check = FALSE);
    bool ActivateBoxDynamic(DWORD id, int it = 9, int steps = 5, float depth = 0.01f);
    void InterpolateBox(DWORD id, float k);
    float FootRadius() const;
    void SetOjectContactCallback(ObjectContactCallbackFun* cb);
    void SetFootCallBack(ObjectContactCallbackFun* cb);
    ObjectContactCallbackFun* ObjectContactCallback();
    static BOOL BorderTraceCallback(collide::rq_result& r, LPVOID p);
    u16  ContactBone() const;
    void update_last_material();
    u16  injurious_material_idx() const;
    const ICollisionDamageInfo* CollisionDamageInfo() const;
    ICollisionDamageInfo* CollisionDamageInfo();
    void GetDesiredPos(Fvector& dpos) const;                      // ⚡

    // ────────────────── импульсы / урон / хиты ────────────────────────────
    void ApplyImpulse(const Fvector& dir, float P);
    void ApplyHit(const Fvector& dir, float P, ALife::EHitType type);
    void BlockDamageSet(u64 steps_num);

    // ─────────────────────── прыжки ───────────────────────────────────────
    void JumpV(const Fvector& vel);
    void Jump(const Fvector& start, const Fvector& end, float time);
    void Jump(const Fvector& end, float time);
    float Jump(const Fvector& end);
    bool  JumpState() const;
    float JumpMinVelTime(const Fvector& end) const;
    void  GetJumpMinVelParam(Fvector& min_vel, float& time, JumpType& type, const Fvector& end) const;
    void  GetJumpParam(Fvector& vel, JumpType& type, const Fvector& end, float time) const;
    void  SetJumpUpVelocity(float v);

    // ──────────────── работа с путём ──────────────────────────────────────
    void Calculate(const xr_vector<DetailPathManager::STravelPathPoint>& path, float speed, u32& travel_pt, float& prec);
    void Calculate(Fvector& vAccel, const Fvector& camDir, float ang_speed, float jump, float dt, bool bLight, bool bNoInterp);
    void PathNearestPoint(const xr_vector<DetailPathManager::STravelPathPoint>& path, const Fvector& pos, int& idx, bool& type);
    void PathNearestPointFindUp(const xr_vector<DetailPathManager::STravelPathPoint>& path, const Fvector& pos, int& idx, float r, bool& near_line);
    void PathNearestPointFindDown(const xr_vector<DetailPathManager::STravelPathPoint>& path, const Fvector& pos, int& idx, float r, bool& near_line);
    void PathDIrPoint(const xr_vector<DetailPathManager::STravelPathPoint>& path, int idx, float dist, float prec, Fvector& dir);
    void PathDIrLine(const xr_vector<DetailPathManager::STravelPathPoint>& path, int idx, float dist, float prec, Fvector& dir);
    void CorrectPathDir(const Fvector& real_dir, const xr_vector<DetailPathManager::STravelPathPoint>& path, int idx, Fvector& corrected_dir);

    void SetPathDir(const Fvector& v);
    const Fvector& GetPathDir() { return _vPathDir; }

    // ─────────────── захват объектов ──────────────────────────────────────
    void PHCaptureObject(CPhysicsShellHolder* object, CPHCaptureBoneCallback* cb = 0);
    void PHCaptureObject(CPhysicsShellHolder* object, u16 element);

    IPHCapture* PHCapture();
    void PHReleaseObject();
    Fvector  PHCaptureGetNearestElemPos(const CPhysicsShellHolder* O);
    Fmatrix  PHCaptureGetNearestElemTransform(CPhysicsShellHolder* O);

    // ────────────────────── вспомогательное ───────────────────────────────
    void Load(LPCSTR section);
    void in_shedule_Update(u32 dt);

    void GetDeathPosition(Fvector& pos) const;
    CObject* ParentObject() { return pObject; }
    IElevatorState* ElevatorState();
    CPHSynchronize* GetSyncItem();
    void SetMaterial(u16 m);
    void SetPhysicsRefObject(CPhysicsShellHolder* ref);
    IPhysicsShellHolder* PhysicsRefObject();
    void NetRelcase();

    // ──────────────── прямой доступ (read‑only) ───────────────────────────
    CPHCharacter* PHCharacter() { return m_character; }
    const CPHCharacter* PHCharacter() const { return m_character; }
    const IPhysicsElement* IElement() const;
    const Fbox& Box() const { return aabb; }
    const Fbox* Boxes() const { return boxes; }
    DWORD        BoxID() const { return m_dwCurBox; }
    bool         isOutBorder() const { return in_dead_area_count > 0; }
    void         setOutBorder() { in_dead_area_count = 1; }

    // ───────────────────── поля (public, нужны снаружи) ───────────────────
public:
    Fvector vExternalImpulse;
    BOOL    bSleep = FALSE;
    bool    bExernalImpulse = false;
    bool    bNonInteractiveMode = false;
    BOOL    gcontact_Was = FALSE;
    float   gcontact_Power = 0.f;
    float   gcontact_HealthLost = 0.f;
    bool    b_exect_position = false;

    // ─────────────────────── приватные данные ─────────────────────────────
private:
    // Хранение результатов ray‑query для обводки границ.
    collide::rq_results storage;                   // ⚡

    static constexpr int path_few_point = 10;

    // Объект‑владелец и связанные контроллеры
    CObject* pObject = nullptr;
    CPHCharacter* m_character = nullptr;
    IPHCapture* m_capture = nullptr;

    // Параметры физики
    float fMass = 0.f;
    float fMinCrashSpeed = 0.f;
    float fMaxCrashSpeed = 0.f;
    float fCollisionDamageFactor = 1.f;
    float fAirControlParam = 0.f;
    float m_fGroundDelayFactor = 0.f;             // ⚡
    BOOL  bIsAffectedByGravity = TRUE;

    // Состояние окружения
    CharacterType eCharacterType = actor;
    EEnvironment  eOldEnvironment = peOnGround;
    EEnvironment  eEnvironment = peOnGround;

    // Геометрия
    Fbox   aabb;
    Fbox   boxes[4];
    DWORD  m_dwCurBox = 0;

    // Трассировка границ
    u32     trying_times[4]{};
    Fvector trying_poses[4]{};
    int     in_dead_area_count = 0;
    u64     block_damage_step_end = 0;

    // Движение
    Fvector vVelocity;
    Fvector vPosition;
    Fvector vPathPoint;
    Fvector _vPathDir;
    int     m_path_size = 0;
    int     m_start_index = 0;
    float   m_path_distance = 0.f;
    float   fLastMotionMag = 0.f;
    float   fActualVelocity = 0.f;
    float   fContactSpeed = 0.f;
    float   fLastUpdateTime = 0.f;

    // Материалы
    u16 m_material = 0;

    // ─────────────── внутренние вспомогательные ───────────────────────────
private:
    void actor_calculate(Fvector& vA, const Fvector& camDir, float ang_speed,
        float jump, float dt, bool bLight);
    void CheckEnvironment(const Fvector& V);
    void TraceBorder(const Fvector& prev_pos);
    void UpdateCollisionDamage();
    bool MakeJumpPath(xr_vector<DetailPathManager::STravelPathPoint>& out_path, u32& travel_point, Fvector& dist_to_enemy);
};
