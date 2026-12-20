#pragma once

#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <assert.h>
#include <math.h>
#include <rwcore.h>
#include <rwplcore.h>
#include <rpworld.h>
#include <rpskin.h>
#include <rphanim.h>
#include <new>
#include <string>
#include <unordered_map>
#include "plugin.h"
#include "re/math/Quaternion.h"
#include "re/math/maths.h"
#include "CRGBA.h"
#include "CMatrix.h"
#include "CEntity.h"
#include "CPhysical.h"
#include "CStoredCollPoly.h"
#include "CAccident.h"
#include "CWeapon.h"
#include "CPedStats.h"
#include "CObject.h"
#include "CAnimBlendAssociation.h"
#include "CPed.h"
#include "game_III/common.h"
#include "RpAnimBlend.h"
#include "CAnimBlock.h"
#include "CCollision.h"

typedef unsigned int uint;
typedef uintptr_t addr;

#include "MemoryMgr.h"

constexpr uint32 BUILD_ID = 0x400;
#define ADAPTHIERARCHY
#define ASCII_STRCMP
#define VCASSOCGROUP

void pedhooks(void);
void pedikhooks(void);
void objecthooks(void);
void handhooks(void);

void *RwMallocAlign(uint size, int alignment);
void RwFreeAlign(void*);
void gtadelete(void*);
void *gta_nw(int);

extern bool bLC01;
extern bool bStoriesAnims;

// from skygfx for rim pipeline
extern void (*AttachRimPipeToRwObject)(RwObject *obj);

enum BoneTag {
	BONE_Invalid = -1,
	BONE_Swaist,
	BONE_Supperlegr,
	BONE_Slowerlegr,
	BONE_Sfootr,
	BONE_Supperlegl,
	BONE_Slowerlegl,
	BONE_Sfootl,
	BONE_Smid,
	BONE_Storso,
	BONE_Shead,
	BONE_Supperarmr,
	BONE_Slowerarmr,
	BONE_SRhand,
	BONE_Supperarml,
	BONE_Slowerarml,
	BONE_SLhand,

	// lc01: extra
	BONE_SRhandCh2 = 25,
	BONE_SRhandCh2Ch1 = 26,
};

enum PedNode {
	PED_WAIST,
	PED_TORSO,	// Smid on PS2/PC, Storso on mobile/xbox. We follow mobile/xbox (makes kicking on ground look better)
	PED_HEAD,
	PED_UPPERARML,
	PED_UPPERARMR,
	PED_HANDL,
	PED_HANDR,
	PED_UPPERLEGL,
	PED_UPPERLEGR,
	PED_FOOTL,
	PED_FOOTR,
	PED_LOWERLEGR,
	// This is not valid apparently
	PED_LOWERLEGL,
	// actual fixed nodes needed for hit col model
	PED_ACTUAL_TORSO,
	PED_ACTUAL_MID,
};

RpAtomic *IsClumpSkinned(RpClump*);
RpHAnimHierarchy* GetAnimHierarchyFromSkinClump(RpClump *clump);
RpHAnimHierarchy* GetAnimHierarchyFromClump(RpClump *clump);
const char *ConvertBoneTag2BoneName(int tag);
BoneTag ConvertPedNode2BoneTag(int node);
bool IsPedModel(int modelId);

template<typename CT, typename DT> inline void*
construct_array(void *mem, CT ctor, DT dtor, int sz, int nelem)
{
	_asm{
		push	nelem
		push	sz
		push	dtor
		push	ctor
		push	mem
		mov	eax, 0x59CCB0	// _construct_new_array
		call	eax
		add	esp, 20
	}
}


template<typename AT, typename FT> inline void
destroy_array(AT mem, FT f)
{
	_asm{
		push	f
		push	mem
		mov	eax, 0x5A0620	// _destroy_new_array
		call	eax
		add	esp, 8
	}
}

struct FpuGuard
{
	unsigned char state[108];
	FpuGuard() { auto* p = state; __asm { mov eax, p } __asm { fnsave[eax] } }
	~FpuGuard() { auto* p = state; __asm { mov eax, p } __asm { frstor[eax] } }
};

int gtastrcmp(const char *s1, const char *s2);
int lcstrcmp(const char *s1, const char *s2);
// Unlike usual string comparison functions, these don't care about greater or lesser
bool faststrcmp(const char* str1, const char* str2);
bool faststrncmp(const char* str1, const char* str2, uint32 count);
bool faststricmp(const char* str1, const char* str2);

struct RpSkin
{
	RwUInt32 numBones;
	RwMatrix* inverseMatrices;
	RwUInt8* indices;
	RwMatrixWeights* weights;
	RwInt32 maxWeightsUsed;
	RwInt32 singleIndex;
	void* data;
};

// TODO: psdk ones are bullshit
RwMatrix* RpHAnimHierarchyGetMatrixArrayPS(RpHAnimHierarchy* hierarchy);
RwInt32 RpHAnimIDGetIndexPS(RpHAnimHierarchy* hierarchy, RwInt32 ID);
const RwMatrixWeights* RpSkinGetVertexBoneWeightsPS(RpSkin* skin);
RwUInt32 RpSkinGetNumBonesPS(RpSkin* skin);
const RwMatrix* RpSkinGetSkinToBoneMatricesPS(RpSkin* skin);
RtQuat* RtQuatRotatePS(RtQuat* quat, const RwV3d* axis, RwReal angle, RwOpCombineType combineOp);

class CAnimBlendSequencePS;
class CAnimBlendHierarchyPS;
//class CAnimBlock;
class CAnimBlendNodePS;
class CAnimBlendAssociationPS;
class CAnimBlendAssocGroupPS;
struct AnimBlendFrameData;
class CAnimBlendClumpDataPS;
class CAnimManagerPS;

//
// Model Info
//

struct CBaseModelInfoPS : public CBaseModelInfo
{
	char* GetModelName(void) { return m_szName; }
	CColModel* GetColModel(void) { return (CColModel*)this->m_pColModel; }
};
static_assert(sizeof(CBaseModelInfoPS) == 0x30, "CBaseModelInfo: wrong size");

struct RwObjectAssociation
{
	union {
		char* name;
		int id;
	};
	RwFrame* out;
};

struct CClumpModelInfoPS : public CBaseModelInfoPS
{
	RpClump* clump;

	RpClump* CreateInstance(void);
	void SetClump(RpClump*);
	void SetFrameIds(RwObjectNameIdAssocation* ids);

	static RpAtomic* SetAtomicRendererCB(RpAtomic*, void*);
	static RwFrame* FindFrameFromNameCB(RwFrame* frame, void* data);
	static RwFrame* FindFrameFromIdCB(RwFrame* frame, void* data);
};
static_assert(sizeof(CClumpModelInfoPS) == 0x34, "CBaseModelInfo: wrong size");

struct CPedModelInfoPS : public CClumpModelInfoPS
{
	int m_animGroup;
	int m_pedType;
	int m_pedStatType;
	int m_carsCanDrive;
	CColModel* m_hitColModel;
	RpAtomic* m_head;
	RpAtomic* m_lhand;
	RpAtomic* m_rhand;

	CPedModelInfoPS(void);
	void SetClump(RpClump* clump);
	void DeleteRwObject(void);
	CColModel* CreateColModel(void);
	void CreateHitColModel(void);
	void CreateHitColModelSkinned(RpClump* clump);

	CColModel* AnimatePedColModelSkinned(RpClump* clump);
	CColModel* AnimatePedColModelSkinnedWorld(RpClump* clump);
	static CColModel* AnimatePedColModel(CColModel* colmodel, RwFrame* frame);
	static CColModel* AnimatePedColModelWorld(CColModel* colmodel, RwFrame* frame);
	CColModel* GetHitColModel(void) { return m_hitColModel; }
	RpAtomic* getHead(void) { return m_head; }
	RpAtomic* getLeftHand(void) { return m_lhand; }
	RpAtomic* getRightHand(void) { return m_rhand; }

	static RwObjectNameIdAssocation m_pPedIds[12];
};

struct CStore_PedModelInfo {
	int numElements;
	std::vector<CPedModelInfoPS> objects;
};

struct CModelInfoPS
{
	static CStore_PedModelInfo ms_pedModelStore;
	static CPedModelInfoPS* AddPedModel(int id);
};

struct CEntityPS : CEntity
{
	uint8 GetType() const { return m_nType; }
	void SetType(uint8 type) { m_nType = type; }
	uint8 GetStatus() const { return m_nStatus; }
	void SetStatus(uint8 status) { m_nStatus = status; }
	CColModel* GetColModel(void) { return CModelInfo::GetModelInfo(m_nModelIndex)->m_pColModel; }
	bool GetIsStatic(void) const { return bIsStatic; }
	void SetIsStatic(bool state) { bIsStatic = state; }
	int16 GetModelIndex(void) const { return m_nModelIndex; }

	RpClump* GetClump(void) {
		assert(RwObjectGetType(m_pRwObject) == rpCLUMP);
		return (RpClump*)m_pRwObject;
	}

	//void SetModelIndex(int id);
	//void Render(void);
	//void PreRender(void);
	void UpdateRpHAnim(void);
	void UpdateRwFrame(void);
	//bool GetIsOnScreen(void);
};
static_assert(sizeof(CEntityPS) == sizeof(CEntity), "CEntity: wrong size");

struct CPedIKPS : CPedIK
{
	void GetComponentPosition(RwV3d& pos, uint32 node);
	int LookInDirection(float phi, float theta);
	void RotateTorso(AnimBlendFrameData*, LimbOrientation*, bool);
	bool RestoreLookAt(void);
	bool PointGunInDirection(float, float);
	bool PointGunInDirectionUsingArm(float, float);
	void RotateHead(void);
	void ExtractYawAndPitchLocalSkinned(AnimBlendFrameData *, float *, float *);
};

struct CPedPS : public CPed
{
	void RenderEx();
	void renderLimb(int node);
	void AddWeaponModel(int id);
	void RemoveWeaponModel(int i);
	void RemoveSpecificWeaponModel(int i);
	bool IsPedHeadAbovePos(float dist);
	char DoesLOSBulletHitPed(CColPoint *colpoint);
	void RemoveBodyPart(int nodeId, bool unk);
	
	void UpdateRpHAnim(void) { ((CEntityPS*)this)->UpdateRpHAnim(); };
	// Using this to abstract nodes of skinned and non-skinned meshes
	CVector GetNodePosition(int32 node);
	void TransformToNode(CVector& pos, int32 node);
	void SizeHead();
	PedNode GetFightMoveNode() const;

	CColModel *GetColModel(void);

	CEntityPS* EntityPS() const { return (CEntityPS*)this; }
	int16 GetModelIndex(void) const { return m_nModelIndex; }
	bool DyingOrDead(void) { return m_ePedState == PEDSTATE_DIE || m_ePedState == PEDSTATE_DEAD; }
	bool OnGround(void) { return m_ePedState == PEDSTATE_FALL || m_ePedState == PEDSTATE_DIE || m_ePedState == PEDSTATE_DEAD; }
	RpClump* GetClump(void) {
		assert(RwObjectGetType(m_pRwObject) == rpCLUMP);
		return (RpClump*)m_pRwObject;
	}
};
static_assert(sizeof(CPedPS) == 0x53C, "CPed: wrong size");

struct CPlayerPedPS : public CPedPS
{
	void ProcessControlEx(void);
};

struct CCutsceneObjectPS : public CObject
{
	struct ObjectExt
	{
		// CCutsceneObject
		bool renderHead;
		bool renderRightHand;
		bool renderLeftHand;

		// CCutsceneHead
		int b;		// unknown
		CCutsceneObjectPS *m_parentObject;
		int d;		// unknown
		int bIsSkinned;

		// CCutsceneHand
		CCutsceneObjectPS *m_pObject;
		int m_Hand;
		RwFrame *m_pHandFrame;
		int m_bIsSkinned;
		int m_nPedIndex;
	};

	CCutsceneObjectPS *ctor(void);
	void SetModelIndex(uint32 id);
	void ProcessControl(void);
	void Render(void);
	void PreRender();

	static std::unordered_map<int32, ObjectExt> objectExt;
	ObjectExt* getExt(void);
	void SetRenderHead(bool r) { getExt()->renderHead = r; }
	bool GetRenderHead(void) { return getExt()->renderHead; }
	void SetRenderRightHand(bool r) { getExt()->renderRightHand = r; }
	bool GetRenderRightHand(void) { return getExt()->renderRightHand; }
	void SetRenderLeftHand(bool r) { getExt()->renderLeftHand = r; }
	bool GetRenderLeftHand(void) { return getExt()->renderLeftHand; }
	void RenderLimb(int id);

	void ctor_orig(void);
	void dtor(void);
	void ProcessControl_orig(void);

	CEntityPS* EntityPS() const { return (CEntityPS*)this; }
	RpClump* GetClump(void) {
		assert(RwObjectGetType(m_pRwObject) == rpCLUMP);
		return (RpClump*)m_pRwObject;
	}

	void SetVTable(CPlaceable* obj, void** address) { *reinterpret_cast<void***>(obj) = address; }
};
static_assert(sizeof(CCutsceneObjectPS) == 0x198, "CCutsceneObject: wrong size");

struct CCutsceneHeadPS : public CCutsceneObjectPS
{
	RwFrame *m_pHeadNode;

	CCutsceneHeadPS *ctor(CObject *object);
	void ProcessControl(void);
	void Render(void);
};
static_assert(sizeof(CCutsceneHeadPS) == 0x19C, "CCutsceneHead: wrong size");

#define MAX_HANDS        (2)
#define MAX_GENDERS      (2)
#define MAX_RACES        (2)
#define MAX_PROPS        (2)

class CCutsceneHandPS : public CCutsceneObjectPS
{
public:
	enum Handedness
	{
		HANDEDNESS_LEFT = 0,
		HANDEDNESS_RIGHT,
		HANDEDNESS_BOTH,
		HANDEDNESS_UNDEFINED,
	};

	enum Gender
	{
		GENDER_MALE = 0,
		GENDER_FEMALE,
		GENDER_SHEMALE,
	};

	enum Race
	{
		RACE_BLACK = 0,
		RACE_WHITE,
	};

	enum Stature
	{
		STATURE_0 = 0,
		STATURE_1
	};

	enum Prop
	{
		PROP_NONE = 0,
		PROP_STICK,
	};

	class HandInstance
	{
	public:
		RpAtomic *m_pAtomic;
		DWORD field_4;
		char m_bHasHands;
		CRGBA m_Color;
		char _pad0[3];
		CVector m_vecPos;
		float m_fAnimTime;
		char m_aName[15];
		char _pad1[1];
		CCutsceneHandPS::Gender m_Gender;
		CCutsceneHandPS::Race m_Race;
		CCutsceneHandPS::Prop m_Prop;
		CCutsceneHandPS::Stature m_Stature;
		CVector m_vecScale;

	private:
		static std::vector<HandInstance> Instances[MAX_HANDS];
	public:
		static std::vector<HandInstance>& GetHandInstances(int32 handIndex) { return Instances[handIndex]; }

		HandInstance()
		{
			Initialise();
		}

		void Initialise();
	};

public:
	static CCutsceneHandPS::HandInstance& GetHand(int32 pedIndex, int32 handIndex);

	static void Init();
	static void InitXML();
	static void CleanUp();

	static void SetupTxd();
	static void DestroyTxd();

	static void InitialiseCharacters();

	CCutsceneHandPS *hand_ctor(CObject *object, Handedness hand);
	void handdtor();
	CCutsceneHandPS *hand_virtual_dtor(char flag);

	void SetModelIndex(unsigned int mi);
	void CreateRwObject();
	void DeleteRwObject();
	void ProcessControl();
	void PreRender();
	void Render();

	static RwMatrix *GetBoneMatrix(RpClump *clump, int bone);
	static void CopyBoneMatrix(RpClump *clump, int bone, RwMatrix *out);
	void UpdateSkin();

	void SetSkinnedModel(int pedIndex, Handedness hand, Gender gender, Race race, Stature stature, Prop prop);
	static RpAtomic *FindHandAtomicByName(RpAtomic *atomic, void *data);
	void InitialiseHandAnimation();

	static int GetModelIndexFromName(const std::string &name);

	static bool IsCutsceneRunning(const std::string &name);

	void ConfigureForCharacter(int id);
	void SetColour(class HandState &hs);
	void SetAnimationTime(class HandState &hs);
	void SetModel(class HandState &hs);
	void SetScale(class HandState &hs);
	void SetPosition(class HandState &hs);
};

static_assert(sizeof(CCutsceneHandPS) == 0x198, "CCutsceneHand: wrong size");

void FrameUpdateCallBackNonSkinnedPS(AnimBlendFrameData *frame, void *arg);
void FrameUpdateCallBackSkinnedPS(AnimBlendFrameData *frame, void *arg);

//extern int &ClumpOffset;
#define RPANIMBLENDCLUMPDATA(o) (RWPLUGINOFFSET(CAnimBlendClumpDataPS*, o, ClumpOffset))
//extern CAnimBlendClumpDataPS *&gpAnimBlendClump;
void* AnimBlendClumpDestroyPS(void* object, RwInt32 offsetInObject, RwInt32 sizeInObject);
void RpAnimBlendClumpUpdateAnimationsPS(RpClump *clump, float timeDelta);
CAnimBlendAssociationPS *RpAnimBlendClumpGetFirstAssociationPS(RpClump *clump);
void RpAnimBlendAllocateDataPS(RpClump *clump);
AnimBlendFrameData *RpAnimBlendClumpFindFramePS(RpClump *clump, const char *name);
AnimBlendFrameData* RpAnimBlendClumpFindBonePS(RpClump* clump, uint32 boneTag);
void RpAnimBlendClumpFillFrameArrayPS(RpClump *clump, AnimBlendFrameData **frames);
void RpAnimBlendClumpInitPS(RpClump *);
bool RpAnimBlendClumpIsInitializedPS(RpClump *clump);
void RpAnimBlendClumpSetBlendDeltasPS(RpClump *clump, uint mask, float delta);
void RpAnimBlendClumpRemoveAllAssociationsPS(RpClump *clump);
void RpAnimBlendClumpRemoveAssociationsPS(RpClump *clump, uint mask);
CAnimBlendAssociationPS *RpAnimBlendClumpGetAssociationPS(RpClump *clump, uint mask);
CAnimBlendAssociationPS *RpAnimBlendClumpGetMainAssociationPS(RpClump *clump, CAnimBlendAssociationPS **, float *);
CAnimBlendAssociationPS *RpAnimBlendClumpGetMainPartialAssociationPS(RpClump *clump);
CAnimBlendAssociationPS *RpAnimBlendClumpGetMainAssociation_NPS(RpClump *clump, int n);
CAnimBlendAssociationPS *RpAnimBlendClumpGetMainPartialAssociation_NPS(RpClump *clump, int n);
CAnimBlendAssociationPS *RpAnimBlendClumpGetFirstAssociationPS(RpClump *clump, uint mask);
CAnimBlendAssociationPS *RpAnimBlendGetNextAssociationPS(CAnimBlendAssociationPS *assoc);
CAnimBlendAssociationPS *RpAnimBlendGetNextAssociationPS(CAnimBlendAssociationPS *assoc, uint mask);

RpAtomic* AtomicRemoveAnimFromSkinCBPS(RpAtomic* atomic, void*);


struct KeyFramePS {
	CQuaternionPS rotation;
	float deltaTime;
};

struct KeyFrameTransPS : KeyFramePS {
	CVector translation;
};

class CLink_CAnimBlendHierarchy {
public:
	CAnimBlendHierarchyPS *item;
	CLink_CAnimBlendHierarchy *prev;
	CLink_CAnimBlendHierarchy *next;

	void Insert(CLink_CAnimBlendHierarchy*);
	void Remove(void);
};

class CLinkList_CAnimBlendHierarchy {
public:
	CLink_CAnimBlendHierarchy head, tail;
	CLink_CAnimBlendHierarchy freeHead, freeTail;
	CLink_CAnimBlendHierarchy *links;

	void Init(int n);
	void Shutdown(void);
	CLink_CAnimBlendHierarchy *Insert(CAnimBlendHierarchyPS**);
	void Remove(CLink_CAnimBlendHierarchy*);
};

#define GETFRAME(seq, i) ((char*)(seq)->keyFrames + (((seq)->flag & 2) ? sizeof(KeyFrameTransPS) : sizeof(KeyFramePS))*(i))
#define GETCFRAME(seq, i) ((char*)(seq)->keyFramesCompressed + (((seq)->flag & 2) ? sizeof(KeyFrameTransPS) : sizeof(KeyFramePS))*(i))

struct AnimBlendFrameUpdateDataPS
{
	int foobar;	// TODO: figure out what this actually means
	CAnimBlendNodePS* nodes[16];
};

// complete
class CAnimBlendSequencePS
{
public:
	enum {
		KF_ROT = 1,
		KF_TRANS = 2
	};
	void *vtable;
	int32 type;
	char name[24];
	int32 numFrames;
	void *keyFrames;
	void *keyFramesCompressed;
	int boneTag;	// can't insert in the middle, code assumes this layout but no size
	
	CAnimBlendSequencePS(void);
	~CAnimBlendSequencePS(void);
	void ctor(void);
	void dtor(void);
	void dtor2(char flag);
	void SetName(const char *name);
	void SetBoneTag(int tag);
	void SetNumFrames(int numFrames, bool TS);
	void RemoveQuaternionFlips(void);

	KeyFramePS* GetKeyFrame(int n) {
		return type & KF_TRANS ?
			&((KeyFrameTransPS*)keyFrames)[n] :
			&((KeyFramePS*)keyFrames)[n];
	};
	bool HasTranslation(void) { return !!(type & KF_TRANS); }
};

template<typename T>
class CLinkPS
{
public:
	T item;
	CLinkPS<T>* prev;
	CLinkPS<T>* next;

	void Insert(CLinkPS<T>* link) {
		link->next = this->next;
		this->next->prev = link;
		link->prev = this;
		this->next = link;
	}
	void Remove(void) {
		this->prev->next = this->next;
		this->next->prev = this->prev;
	}
};

template<typename T>
class CLinkListPS
{
public:
	CLinkPS<T> head, tail;
	CLinkPS<T> freeHead, freeTail;
	CLinkPS<T> *links;

	void Init(int n){
		links = new CLinkPS<T>[n];
		head.next = &tail;
		tail.prev = &head;
		freeHead.next = &freeTail;
		freeTail.prev = &freeHead;
		while(n--)
			freeHead.Insert(&links[n]);
	}
	void Shutdown(void){
		delete[] links;
		links = nil;
	}
	void Clear(void){
		while(head.next != &tail)
			Remove(head.next);
	}
	CLinkPS<T> *Insert(T const &item){
		CLinkPS<T> *node = freeHead.next;
		if(node == &freeTail)
			return nil;
		node->item = item;
		node->Remove();		// remove from free list
		head.Insert(node);
		return node;
	}
	CLinkPS<T> *InsertSorted(T const &item){
		CLinkPS<T> *sort;
		for(sort = head.next; sort != &tail; sort = sort->next)
			if(sort->item.sort >= item.sort)
				break;
		CLinkPS<T> *node = freeHead.next;
		if(node == &freeTail)
			return nil;
		node->item = item;
		node->Remove();		// remove from free list
		sort->prev->Insert(node);
		return node;
	}
	void Remove(CLinkPS<T> *link){
		link->Remove();		// remove from list
		freeHead.Insert(link);	// insert into free list
	}
	int32 Count(void){
		int n = 0;
		CLinkPS<T> *lnk;
		for(lnk = head.next; lnk != &tail; lnk = lnk->next)
			n++;
		return n;
	}
};

// complete
class CAnimBlendHierarchyPS
{
public:
	char name[24];
	CAnimBlendSequencePS *sequences;
	int16 numSequences;
	int16 compressed;
	float totalLength;
	CLinkPS<CAnimBlendHierarchyPS*>* linkPtr;

	CAnimBlendHierarchyPS(void);
	~CAnimBlendHierarchyPS(void);
	void dtor(void);
	void Shutdown(void);
	void SetName(const char *name);
	void CalcTotalTime(void);
	void RemoveQuaternionFlips(void);
	void RemoveAnimSequences(void);
	void Uncompress(void);
	void RemoveUncompressedData(void);

	void CalcTotalTimeCompressed(void);
};

//class CAnimBlock
//{
//public:
//	char name[24];
//	int32 firstIndex;	// into CAnimBlock::ms_aAnimations[]
//	int32 numAnims;
//};

// complete
class CAnimBlendNodePS
{
public:
	float theta;
	float invSin;
	int frameA;
	int frameB;
	float remainingTime;
	CAnimBlendSequencePS *sequence;		// !!
	CAnimBlendAssociationPS *association;	// reference to owner

	//void CalcDeltasCompressed(void);
	//void SetupKeyFrameCompressed(void);
	void Init(void);
	bool Update(CVector& trans, CQuaternionPS& rot, float weight);
	bool NextKeyFrame(void);
	bool FindKeyFrame(float t);
	void CalcDeltas(void);
	void GetCurrentTranslation(CVector& trans, float weight);
	void GetEndTranslation(CVector& trans, float weight);
};

// complete
class CAnimBlendAssociationPS
{
public:
	enum {
		// callbackType
		CB_NONE,
		CB_FINISH,
		CB_DELETE
	};
	
	void *vtable;
	CAnimBlendLink link;
	int32 numNodes;				// taken from CAnimBlendClumpData::numFrames
	CAnimBlendNodePS *nodes;
	CAnimBlendHierarchyPS *hierarchy;		// !!
	float blendAmount;
	float blendDelta;
	float currentTime;
	float speed;
	float timeStep;
	int animId;
	int flags;
	int callbackType;
	void (*callback)(CAnimBlendAssociationPS*, void*);
	void *callbackArg;

	bool IsRunning(void) { return !!(flags & ASSOC_RUNNING); }
	bool IsRepeating(void) { return !!(flags & ASSOC_REPEAT); }
	bool IsPartial(void) { return !!(flags & ASSOC_PARTIAL); }
	bool IsMovement(void) { return !!(flags & ASSOC_MOVEMENT); }
	bool HasTranslation(void) { return !!(flags & ASSOC_HAS_TRANSLATION); }
	bool HasXTranslation(void) { return !!(flags & ASSOC_HAS_X_TRANSLATION); }

	float GetBlendAmount(float weight) { return IsPartial() ? blendAmount : blendAmount * weight; }
	CAnimBlendNodePS* GetNode(int i) { return &nodes[i]; }

	CAnimBlendAssociationPS(void);
	CAnimBlendAssociationPS(CAnimBlendAssociationPS&);
	CAnimBlendAssociationPS::CAnimBlendAssociationPS(CAnimBlendAssociationPS &a, RpClump *clump);
	~CAnimBlendAssociationPS(void);
	void ctor(void);
	void dtor(void);
	void dtor2(char flag);
	void Init(RpClump *clump, CAnimBlendHierarchyPS *anim);
	void Init(CAnimBlendAssociationPS&);
	void AllocateAnimBlendNodeArray(int);
	void FreeAnimBlendNodeArray(void);
	void SetCurrentTime(float time);
	void SyncAnimation(CAnimBlendAssociationPS *anim);
	void Start(float time);
	void SetBlend(float blendAmount, float blendDelta);
	void SetDeleteCallback(void (*callback)(CAnimBlendAssociationPS*, void*), void *arg);
	void SetFinishCallback(void (*callback)(CAnimBlendAssociationPS*, void*), void *arg);
	bool UpdateTime(float f1, float f2);
	bool UpdateBlend(float f);
	static CAnimBlendAssociationPS* FromLink(CAnimBlendLink* l) {
		return (CAnimBlendAssociationPS*)((uint8*)l - offsetof(CAnimBlendAssociationPS, link));
	}
	void CopyForClump(CAnimBlendAssociationPS &anim, RpClump *clump);
};

#ifdef VCASSOCGROUP
struct tAnimBlendAssocGroupEx
{
	int32 firstAnimId = 0;
	int32 groupId = -1;	// id of self in ms_aAnimAssocGroups
};
#endif // VCASSOCGROUP

// complete
class CAnimBlendAssocGroupPS
{
public:
	CAnimBlendAssociationPS *assocList;
	int32 numAssociations;

	CAnimBlendAssocGroupPS(void);
	~CAnimBlendAssocGroupPS(void);
	void ctor(void);
	void dtor(void);
	void DestroyAssociations(void);
	CAnimBlendAssociationPS* GetAnimation(uint32 id);
	CAnimBlendAssociationPS* GetAnimation(const char* name);
	CAnimBlendAssociationPS* CopyAnimation(uint32 id);
	CAnimBlendAssociationPS* CopyAnimation(const char* name);
	void CreateAssociations(const char* name);
	void CreateAssociations(const char* blockName, RpClump* clump, const char** animNames, int numAssocs);

	CAnimBlendAssociationPS *CopyAnimation(uint i, RpClump *clump);
	CAnimBlendAssociationPS *CopyAnimation(const char *name, RpClump *clump);
	// need non-overloaded function for inline assembly
	CAnimBlendAssociationPS *CopyAnimationNoClump(const char *name) { return CopyAnimation(name); }
	CAnimBlendAssociationPS *CopyAnimationForClump(const char *name, RpClump *clump) { return CopyAnimation(name, clump); }
};

// complete
class CAnimBlendClumpDataPS
{
public:
	CAnimBlendLink link;
	int32 numFrames;
	//int32 modelNumber;	// doesn't seem to be used
	union {
		CVector2D* m_vecVelocity2d;
		CVector* m_vecVelocity3d;
	};
	AnimBlendFrameData *frames;

	CAnimBlendClumpDataPS(void);
	~CAnimBlendClumpDataPS(void);
	void ctor(void);
	void dtor(void);
	void SetNumberOfFrames(int n);
	void SetNumberOfBones(int n) { SetNumberOfFrames(n); }
	void ForAllFrames(void (*cb)(AnimBlendFrameData*, void*), void *arg);
};

struct AnimAssocDescPS
{
	int32 animId;
	int32 flags;
};

struct AnimAssocDefinitionPS
{
	char const *name;
	char const *blockName;
	int32 modelIndex;
	int32 numAnims;
	char const **animNames;
	AnimAssocDescPS* animDescs;
};

// complete
class CAnimManagerPS
{
public:
	static void Initialise(void);
	static void Shutdown(void);
	static void UncompressAnimation(CAnimBlendHierarchyPS *hier);
	static CAnimBlock *GetAnimationBlock(const char *name);
	static CAnimBlendHierarchyPS *GetAnimation(const char *name, CAnimBlock *animBlock);
	static CAnimBlendHierarchyPS* GetAnimation(int32 n) { return &ms_aAnimations[n]; }
	static const char *GetAnimGroupName(int i);
	static CAnimBlendAssociationPS *CreateAnimAssociation(int groupId, int animId);
	static CAnimBlendAssociationPS *CreateAnimAssociation(int groupId, int animId, RpClump *clump);
	static CAnimBlendAssociationPS *GetAnimAssociation(int groupId, int animId);
	static CAnimBlendAssociationPS *GetAnimAssociation(int groupId, const char *name);
	static CAnimBlendAssociationPS *AddAnimation(RpClump *clump, int groupId, int animId);
	static CAnimBlendAssociationPS *AddAnimationAndSync(RpClump *clump, CAnimBlendAssociationPS *, int groupId, int animId);
	static CAnimBlendAssociationPS *BlendAnimation(RpClump *clump, int groupId, int animId, float speed);
	static void LoadAnimFiles(void);
	static void LoadAnimFile(const char*);
	static void LoadAnimFile(int, bool);
	static void RemoveLastAnimFile(void);

	static int &ms_numAnimations;
	static CAnimBlendHierarchyPS *&ms_aAnimations;
	static int &ms_numAnimBlocks;
	static CAnimBlock *ms_aAnimBlocks;
	static CAnimBlendAssocGroupPS*& ms_aAnimAssocGroups;
	static std::unordered_map<uintptr, tAnimBlendAssocGroupEx> ms_aAnimAssocGroupsEx;
	static AnimAssocDefinitionPS *&ms_aAnimAssocDefinitions;	// 25
	static CLinkListPS<CAnimBlendHierarchyPS*> &ms_animCache;
};

extern uint8_t nNumAnimGroups;

extern std::unordered_map<short, std::unordered_map<short, CVector>> weaponModelOffsets;
