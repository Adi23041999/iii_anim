#include "iii_anim.h"
#include <array>
#include "CVisibilityPlugins.h"
#include "CPools.h"
#include "CGame.h"
#include "CParticle.h"
#include "CTempColModels.h"
#include "CWeaponInfo.h"
#include "CTheScripts.h"

typedef void(__thiscall* ProcessControl_t)(CPlayerPed* pPed);
static ProcessControl_t CPlayerPed__ProcessControl = nullptr;

template<typename AT>
HMODULE GetModuleHandleFromAddress(AT address)
{
	HMODULE result = nullptr;
	GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, LPCTSTR(address), &result);
	return result;
}

WRAPPER RwObject *LookForBatCB(RwObject *object, void *data) { EAXJMP(0x518BF0); }

#define FIREHEADFIXES

class CWeaponAtomicData {
public:
	CWeaponAtomicData() :
		m_pAtomic(nullptr),
		m_bCanRender(true),
		m_vecRenderOffset(CVector(0.0f, 0.0f, 0.0f)), lhand(false)
	{}
	RpAtomic* m_pAtomic;
	bool m_bCanRender;
	CVector m_vecRenderOffset;
	bool lhand;
};
std::unordered_map<int32, CWeaponAtomicData> weaponAtomics;

CVector& ToCVector(RwV3d& vec)
{
	return *(CVector*)&vec;
}

extern "C" __declspec(dllexport) RpAtomic *IIIAnimGetPedWeaponAtomic(CPedPS *ped)
{
	int pedid = CPools::GetPedRef(ped);
	return weaponAtomics[pedid].m_pAtomic;
}
extern "C" __declspec(dllexport) void IIIAnimSetPedWeaponAtomic(CPedPS* ped, RpAtomic* atomic)
{
	int pedid = CPools::GetPedRef(ped);
	weaponAtomics[pedid].m_pAtomic = atomic;
}
extern "C" __declspec(dllexport) void IIIAnimSetWeaponCanRender(CPedPS* ped, bool canRender)
{
	int pedid = CPools::GetPedRef(ped);
	weaponAtomics[pedid].m_bCanRender = canRender;
}
extern "C" __declspec(dllexport) void IIIRemoveSpecificWeaponModel(CPedPS* ped, int id)
{
	ped->RemoveSpecificWeaponModel(id);
}
extern "C" __declspec(dllexport) void IIISwitchWeaponModelNode(CPedPS* ped, bool lhand)
{
	int pedid = CPools::GetPedRef(ped);
	weaponAtomics[pedid].lhand = lhand;
}

// TODO: should be deprecated
//extern "C" __declspec(dllexport) void LC01AnimSetWeaponCanRender(CPedPS* ped, bool canRender)
//{
//	IIIAnimSetWeaponCanRender(ped, canRender);
//}
//extern "C" __declspec(dllexport) void LC01RemoveSpecificWeaponModel(CPedPS* ped, int id)
//{
//	IIIRemoveSpecificWeaponModel(ped, id);
//}
//extern "C" __declspec(dllexport) void LC01SwitchWeaponModelNode(CPedPS* ped, bool lhand)
//{
//	IIISwitchWeaponModelNode(ped, lhand);
//}


int frameptr;
int otherptr;
int thisptr;


void
CEntityPS::UpdateRpHAnim(void)
{
	RpHAnimHierarchy* hier = GetAnimHierarchyFromSkinClump(GetClump());
	RpHAnimHierarchyUpdateMatrices(hier);
}


RpMaterial*
SetLimbAlphaCB(RpMaterial *material, void *data)
{
	material->color.alpha = *(int*)data;
	return material;
}

void CPedPS::RenderEx()
{
	if (IsClumpSkinned(GetClump())) {
		renderLimb(PED_HEAD);
		renderLimb(PED_HANDL);
		renderLimb(PED_HANDR);
		int pedid = CPools::GetPedRef(this);
		auto& atomicData = weaponAtomics[pedid];
		RpAtomic* atomic = atomicData.m_pAtomic;
		if (atomic && atomicData.m_bCanRender) {
			RpHAnimHierarchy* hier = GetAnimHierarchyFromSkinClump(GetClump());
			assert(hier);
			bool lhand = atomicData.lhand;
			int idx = RpHAnimIDGetIndexPS(hier, m_apFrames[lhand ? PED_HANDL : PED_HANDR]->m_nNodeId);
			RwFrame* frame = RpAtomicGetFrame(atomic);
			assert(frame);
			auto& mat = frame->modelling;
			mat = RpHAnimHierarchyGetMatrixArrayPS(hier)[idx];

			auto offset = atomicData.m_vecRenderOffset;
			if (offset.x != 0.0f || offset.y != 0.0f || offset.z != 0.0f) {
				offset = ToCVector(mat.right) * offset.x
					+ ToCVector(mat.up) * offset.y
					+ ToCVector(mat.at) * offset.z;

				ToCVector(mat.pos) += offset;
			}

			RwFrameUpdateObjects(frame);
			atomic->renderCallBack(atomic);
		}
	}
}

void
CPedPS::renderLimb(int node)
{
	RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(GetClump());
	int idx = RpHAnimIDGetIndexPS(hier, m_apFrames[node]->m_nNodeId);
	RwMatrix *mat = &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx];
	CPedModelInfoPS *mi = (CPedModelInfoPS *)CModelInfo::GetModelInfo(GetModelIndex());
	RpAtomic *atomic;
	switch(node){
	case PED_HEAD:
		atomic = mi->getHead();
		break;
	case PED_HANDL:
		atomic = mi->getLeftHand();
		break;
	case PED_HANDR:
		atomic = mi->getRightHand();
		break;
	default:
		return;
	}
	if(atomic == nil)
		return;

	RwFrame *frame = RpAtomicGetFrame(atomic);
	*RwFrameGetMatrix(frame) = *mat;
	RwFrameUpdateObjects(frame);
	int alpha = CVisibilityPlugins::GetClumpAlpha(GetClump());
	RpGeometryForAllMaterials(RpAtomicGetGeometry(atomic), SetLimbAlphaCB, &alpha);
	RpAtomicRender(atomic);
}

void
CPedPS::AddWeaponModel(int id)
{
	if (id != -1) {
		int pedid = CPools::GetPedRef(this);

		CClumpModelInfoPS* clumpInfo = (CClumpModelInfoPS*)CModelInfo::GetModelInfo(id);
		RpAtomic* atomic = nullptr;
		if (clumpInfo->clump)
			atomic = ((RpAtomic * (__thiscall*)(void*)) (*(void***)clumpInfo)[3])(clumpInfo);
			//atomic = ((RpAtomic * (__thiscall*)(void*)) clumpInfo->vtable[3])(clumpInfo);
		
#ifdef PED_SKIN
		if (IsClumpSkinned(GetClump())) {
			
			if (weaponAtomics[pedid].m_pAtomic)
				RemoveWeaponModel(-1);
			weaponAtomics[pedid].m_pAtomic = atomic;
			weaponAtomics[pedid].m_vecRenderOffset = { 0.0f, 0.0f, 0.0f };
			auto it = weaponModelOffsets.find(id);
			if (it != weaponModelOffsets.end()) {
				auto it2 = it->second.find(m_nModelIndex);
				if (it2 != it->second.end()) {
					weaponAtomics[pedid].m_vecRenderOffset = it2->second;
				} else {
					it2 = it->second.find(-1);
					if (it2 != it->second.end()) {
						weaponAtomics[pedid].m_vecRenderOffset = it2->second;
					}
				}
			}
			if(id == MODEL_FINGERS)	// finger
				AttachRimPipeToRwObject((RwObject*)atomic);
		}
		else
#endif
		{
			RwFrameDestroy(RpAtomicGetFrame(atomic));
			RpAtomicSetFrame(atomic, m_apFrames[PED_HANDR]->m_pFrame);
			RpClumpAddAtomic(GetClump(), atomic);
		}
		m_nWepModelID = id;
	}
}

void
CPedPS::RemoveWeaponModel(int id)
{
	// modelId is not used!! This function just removes the current weapon.
#ifdef PED_SKIN
	if (IsClumpSkinned(GetClump())) {
		int pedid = CPools::GetPedRef(this);
		
		RpAtomic *atomic = weaponAtomics[pedid].m_pAtomic;
		if (atomic) {
			RwFrame* frm = RpAtomicGetFrame(atomic);
			RpAtomicDestroy(atomic);
			RwFrameDestroy(frm);
			weaponAtomics[pedid].m_pAtomic = nil;
		}
	}
	else
#endif
		RwFrameForAllObjects(m_apFrames[PED_HANDR]->m_pFrame, (RwObjectCallBack)0x4CF950, nil);
	m_nWepModelID = -1;
}

void
CPedPS::RemoveSpecificWeaponModel(int id)
{
	if (m_nWepModelID == id) {
#ifdef PED_SKIN
		if (IsClumpSkinned(GetClump())) {
			int pedid = CPools::GetPedRef(this);
			
			RpAtomic* atomic = weaponAtomics[pedid].m_pAtomic;
			if (atomic) {
				RwFrame* frm = RpAtomicGetFrame(atomic);
				RpAtomicDestroy(atomic);
				RwFrameDestroy(frm);
				weaponAtomics[pedid].m_pAtomic = nil;
			}
		}
		else
#endif
			RwFrameForAllObjects(this->m_apFrames[PED_HANDR]->m_pFrame, (RwObjectCallBack)0x4CF950, NULL);	// RemoveAllModelCB
		m_nWepModelID = -1;
	}
}

bool
CPedPS::IsPedHeadAbovePos(float dist)
{
	return dist + GetPosition().z < GetNodePosition(PED_HEAD).z;
}

char
CPedPS::DoesLOSBulletHitPed(CColPoint *colpoint)
{
#ifdef FIX_BUGS
	return 1;
#else
	uint8 retVal = 2;

	float headZ = GetNodePosition(PED_HEAD).z;

	if (m_nPedState == PED_FALL)
		retVal = 1;

	float colZ = colPoint.point.z;
	if (colZ < headZ)
		retVal = 1;

	if (headZ + 0.2f <= colZ)
		retVal = 0;

	return retVal;
#endif
}

void __declspec(naked)
cped_prerender_hook1(void)
{
	_asm{
		add	esp, 0x1C
		mov	ecx, [esp+0xC]
		push	dword ptr [ecx+4Ch]
		call	IsClumpSkinned
		add	esp, 4
		test	eax, eax
		je	x
		mov	ecx, [esp+0xC]
		call	CEntityPS::UpdateRpHAnim

		mov	ecx, [esp+0xC]
		call    CPedPS::SizeHead
	x:

		mov	eax, [esp+0xC]
		push	dword ptr 0x4CFE1E
		retn
	}
}

void
PreRender2(void)
{
	frameptr += 0x88;
	CPedPS *ped = *(CPedPS**)(frameptr-0x7C);
	RwV3d *vec = (RwV3d*)(frameptr-0x64);
	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[ped->m_nBodyPartBleeding]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[ped->m_nBodyPartBleeding]->m_pFrame; f; f = (RwFrame *)f->object.parent )
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

void __declspec(naked)
cped_prerender_hook2(void)
{
	_asm{
		mov	[esp+0x30], 0
		mov	[frameptr], esp
		pushad
		call	PreRender2
		popad
		push	dword ptr 0x4CFED2
		retn
	}
}

void
CalculateNewVelocity(void)
{
	frameptr += 0x40;
	CPedPS *ped = (CPedPS*)thisptr;
	LimbOrientation *orient = (LimbOrientation*)(frameptr-0x10);

	if(IsClumpSkinned(ped->GetClump())){
		/*
		orient->theta = RAD2DEG(orient->phi);
		RwV3d axis = { -1.0f, 0.0f, 0.0f };
		RtQuatRotatePS(&ped->m_apFrames[PED_Supperlegl]->hanimframe->q, &axis, orient->theta, rwCOMBINEPRECONCAT);
		RtQuatRotatePS(&ped->m_apFrames[PED_Supperlegr]->hanimframe->q, &axis, orient->theta, rwCOMBINEPRECONCAT);
		ped->bfFlagsI |= 0x20;
		*/

		orient->m_fPitch = RADTODEG(orient->m_fYaw);
		RwV3d axis1 = { 1.0f, 0.0f, 0.0f };
		RwV3d axis2 = { 0.0f, 0.0f, 1.0f };
		RtQuatRotatePS(&ped->m_apFrames[PED_UPPERLEGL]->m_pAnimFrame->q, &axis2, RADTODEG(0.1f), rwCOMBINEPOSTCONCAT);
		RtQuatRotatePS(&ped->m_apFrames[PED_UPPERLEGL]->m_pAnimFrame->q, &axis1, orient->m_fPitch, rwCOMBINEPOSTCONCAT);
		RtQuatRotatePS(&ped->m_apFrames[PED_UPPERLEGR]->m_pAnimFrame->q, &axis2, RADTODEG(0.1f), rwCOMBINEPOSTCONCAT);
		RtQuatRotatePS(&ped->m_apFrames[PED_UPPERLEGR]->m_pAnimFrame->q, &axis1, orient->m_fPitch, rwCOMBINEPOSTCONCAT);
		ped->bDontAcceptIKLookAts = true;

	}else{
		orient->m_fPitch = 0.0f;
		ped->m_PedIK.RotateTorso(ped->m_apFrames[PED_UPPERLEGL], *orient, 0);
		ped->m_PedIK.RotateTorso(ped->m_apFrames[PED_UPPERLEGR], *orient, 0);
	}
}

void __declspec(naked)
CalculateNewVelocity_hook(void)
{
	_asm{
		mov	[frameptr], esp
		mov	[thisptr], ebx
		pushad
		sub	esp,108
		fsave	[esp]
		call	CalculateNewVelocity
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x4C78C7
		retn
	}
}

void
PlayFootSteps1(void)
{
	CPedPS *ped = (CPedPS*)thisptr;
	RwV3d *vec = (RwV3d*)(frameptr+0x18);
	vec->x = vec->y = vec->z = 0.0f;
	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[PED_FOOTL]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[PED_FOOTL]->m_pFrame; f; f = (RwFrame *)f->object.parent )
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

void
PlayFootSteps2(void)
{
	CPedPS *ped = (CPedPS*)thisptr;
	RwV3d *vec = (RwV3d*)(frameptr+0x3C);
	vec->x = vec->y = vec->z = 0.0f;
	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[PED_FOOTR]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[PED_FOOTR]->m_pFrame; f; f = (RwFrame *)f->object.parent )
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

void __declspec(naked)
PlayFootSteps_hook1(void)
{
	_asm{
		mov	[frameptr], esp
		mov	[thisptr], ebx
		pushad
		sub	esp,108
		fsave	[esp]
		call	PlayFootSteps1
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x4CC855
		retn
	}
}

void __declspec(naked)
PlayFootSteps_hook2(void)
{
	_asm{
		mov	[frameptr], esp
		mov	[thisptr], ebx
		pushad
		sub	esp,108
		fsave	[esp]
		call	PlayFootSteps2
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x4CCA3F
		retn
	}
}

void
Attack1(void)
{
	frameptr += 0x80;
	CPedPS *ped = (CPedPS*)thisptr;
	RwV3d *vec = (RwV3d*)(frameptr-0x48);
	int weapon = *(int*)(frameptr-0x7C);
	RwV3d *wvec = (RwV3d*)(weapon+0x28);
	*vec = *wvec;
	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[PED_HANDR]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[PED_HANDR]->m_pFrame; f; f = (RwFrame *)f->object.parent )
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

// single handed weapon
void
Attack2(void)
{
	frameptr += 0x80;
	CPedPS *ped = (CPedPS*)thisptr;
	CAnimBlendAssociationPS *blendAssoc = (CAnimBlendAssociationPS*)otherptr;
	RwV3d *vec = (RwV3d*)(frameptr-0x54);
	int n = blendAssoc->animId == 46 ? PED_FOOTR : PED_HANDR;
	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[n]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[n]->m_pFrame; f; f = (RwFrame *)f->object.parent )
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

void __declspec(naked)
Attack_hook1(void)
{
	_asm{
		mov	[frameptr], esp
		mov	[thisptr], ebx
		pushad
		sub	esp,108
		fsave	[esp]
		call	Attack1
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x4E70F1
		retn
	}
}

void __declspec(naked)
Attack_hook2(void)
{
	_asm{
		mov	[frameptr], esp
		mov	[otherptr], ebp
		mov	[thisptr], ebx
		pushad
		sub	esp,108
		fsave	[esp]
		call	Attack2
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x4E6EA0
		retn
	}
}

void
FireInstantHit(void)
{
	frameptr += 0x4C0;
	CPedPS *ped = *(CPedPS**)(frameptr+0x4);
	RwV3d *vec = (RwV3d*)(frameptr-0x43C);

	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[PED_HANDR]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[PED_HANDR]->m_pFrame; f; f = (RwFrame *)f->object.parent )
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

void __declspec(naked)
FireInstantHit_hook(void)
{
	_asm{
		mov	[frameptr], esp
		pushad
		sub	esp,108
		fsave	[esp]
		call	FireInstantHit
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x55D838
		retn
	}
}

void
FinishLaunchCB1(void)
{
	frameptr += 0x88;
	CPedPS *ped = (CPedPS*)otherptr;
	RwV3d *vec = (RwV3d*)(frameptr-0x40);
	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[PED_FOOTL]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[PED_FOOTL]->m_pFrame; f; f = (RwFrame *)f->object.parent )
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

void
FinishLaunchCB2(void)
{
	frameptr += 0x88;
	CPedPS *ped = (CPedPS*)otherptr;
	RwV3d *vec = (RwV3d*)(frameptr-0x40);
	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[PED_FOOTR]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[PED_FOOTR]->m_pFrame; f; f = (RwFrame *)f->object.parent )
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

void __declspec(naked)
FinishLaunchCB_hook1(void)
{
	_asm{
		mov	[frameptr], esp
		mov	[otherptr], ebp
		pushad
		sub	esp,108
		fsave	[esp]
		call	FinishLaunchCB1
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x4D7837
		retn
	}
}

void __declspec(naked)
FinishLaunchCB_hook2(void)
{
	_asm{
		mov	[frameptr], esp
		mov	[otherptr], ebp
		pushad
		sub	esp,108
		fsave	[esp]
		call	FinishLaunchCB2
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x4D798F
		retn
	}
}

void
Fight(void)
{
	frameptr += 0x88;
	CPedPS *ped = (CPedPS*)otherptr;
	RwV3d *vec = (RwV3d*)(frameptr-0x1C);
	int n = PED_HEAD;
	switch (ped->m_nCurFightMove) {
	case 1: case 7: case 11:
		n = PED_HANDR;
		break;
	case 6:
		n = PED_HANDL;
		break;
	case 8: case 9: case 10: case 12:
		n = PED_FOOTR;
		break;
	case 5:
		n = PED_HEAD;
		break;
	case 4:
		n = PED_LOWERLEGR;
		break;
	}
	
	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[n]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[n]->m_pFrame; f; f = (RwFrame *)f->object.parent )
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

void __declspec(naked)
Fight_hook(void)
{
	_asm{
		mov	[frameptr], esp
		mov	[otherptr], ebp
		pushad
		sub	esp,108
		fsave	[esp]
		call	Fight
		frstor	[esp]
		add	esp,108
		popad
		xor ebx, ebx
		push	dword ptr 0x4E8BE8
		retn
	}
}

void
CopAI(void)
{
	frameptr += 0x90;
	CPedPS *ped = (CPedPS*)thisptr;
	RwV3d *vec = (RwV3d*)(frameptr-0x60);
	if(IsClumpSkinned(ped->GetClump())){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[PED_HANDR]->m_nNodeId);
		RwV3dTransformPoints(vec, vec, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
	}else{
		for(RwFrame *f = ped->m_apFrames[PED_HANDR]->m_pFrame; f; f = (RwFrame *)f->object.parent)
			RwV3dTransformPoints(vec, vec, 1, &f->modelling);
	}
}

void __declspec(naked)
CopAI_hook(void)
{
	_asm{
		mov	[frameptr], esp
		mov	[thisptr], ebx
		pushad
		sub	esp,108
		fsave	[esp]
		call	CopAI
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x4C201F
		retn
	}
}

void
StartFightDefend(void)
{
	CPedPS *ped = (CPedPS*)otherptr;
	RwMatrix mat;
	CVector v1, v2;
	v2.x = v2.y = 0.0f;
	v2.z = 0.1f;

	if(IsClumpSkinned(ped->GetClump())){
		RwV3d pos;
		pos.x = pos.y = pos.z = 0.0f;
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ped->GetClump());
		RwInt32 idx = RpHAnimIDGetIndexPS(hier, ped->m_apFrames[PED_HEAD]->m_nNodeId);
		RwV3dTransformPoints(&pos, &pos, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
		for(int i = 0; i < 4; i++){
			v1.x = pos.x - 0.2f * ped->m_matrix.GetUp().x;
			v1.y = pos.y - 0.2f * ped->m_matrix.GetUp().y;
			v1.z = pos.z - 0.2f * ped->m_matrix.GetUp().z;
			CParticle::AddParticle(PARTICLE_BLOOD, v1, v2, 0, 0.0f, 0, 0, 0, 0);
		}
	}else{
		CPedIKPS::GetWorldMatrix(ped->m_apFrames[PED_HEAD]->m_pFrame, &mat);
		for(int i = 0; i < 4; i++){
			v1.x = mat.pos.x - 0.2f * ped->m_matrix.GetUp().x;
			v1.y = mat.pos.y - 0.2f * ped->m_matrix.GetUp().y;
			v1.z = mat.pos.z - 0.2f * ped->m_matrix.GetUp().z;
			CParticle::AddParticle(PARTICLE_BLOOD, v1, v2, 0, 0.0f, 0, 0, 0, 0);
		}
	}
}

void __declspec(naked)
StartFightDefend_hook(void)
{
	_asm{
		mov	[otherptr], ebp
		pushad
		sub	esp,108
		fsave	[esp]
		call	StartFightDefend
		frstor	[esp]
		add	esp,108
		popad
		push	dword ptr 0x4E78E4
		retn
	}
}



CColModel*
CPedPS::GetColModel(void)
{
	//if(IsClumpSkinned(GetClump()))
	//	return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(m_nModelIndex))->AnimatePedColModelSkinned(GetClump());
	//if(UseGroundColModel())
	//	return &CTempColModels::ms_colModelPedGroundHit;
	//return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(m_nModelIndex))->m_hitColModel;

#ifdef PED_SKIN
	if (IsClumpSkinned(GetClump()))
		return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(GetModelIndex()))->AnimatePedColModelSkinned(GetClump());
	else
#endif
		if (UseGroundColModel())
			return &CTempColModels::ms_colModelPedGroundHit;
		else
#ifdef ANIMATE_PED_COL_MODEL
			return CPedModelInfoPS::AnimatePedColModel(
				((CPedModelInfoPS*)CModelInfo::GetModelInfo(GetModelIndex()))->GetHitColModel()
				, RpClumpGetFrame(GetClump()));
#else
			return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(GetModelIndex()))->GetHitColModel();
#endif
}

void __declspec(naked)
ProcessLineOfSightSectorList_hook2(void)
{
	_asm{
		call	CPedPS::GetColModel
		mov	edx,eax
		push	0x4B0D77
		retn
	}
}

bool bUseWorldCoordsForFightStrike;
bool bUseWorldCoordsForFight;
CColModel &CTempColModels__ms_colModelPed1 = *(CColModel*)0x726CB0;

//#ifdef FIREHEADFIXES
//CColModel*
//GetFightColModel(CPedPS *ped, CPedPS* nearPed)
//{
//	if(IsClumpSkinned(ped->GetClump())){
//		bUseWorldCoordsForFightStrike = true;
//		return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->GetModelIndex()))->AnimatePedColModelSkinnedWorld(ped->GetClump());
//	}
//	bUseWorldCoordsForFightStrike = false;
//	if(nearPed->OnGround() || !nearPed->IsPedHeadAbovePos(-0.3f))
//		return &CTempColModels::ms_colModelPedGroundHit;
//	return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->GetModelIndex()))->GetHitColModel();
//}
//#else
CColModel*
GetFightColModel(CPedPS* ped)
{
	//if (IsClumpSkinned(ped->m_pRwClump))
	//	return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->m_nModelIndex))->AnimatePedColModelSkinned(ped->m_pRwClump);
	//if (ped->m_ePedState == PEDSTATE_FALL || ped->m_ePedState == PEDSTATE_DIE || ped->m_ePedState == PEDSTATE_DEAD || !ped->IsPedHeadAbovePos(-0.3f))
	//	return &CTempColModels::ms_colModelPedGroundHit;
	//return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->m_nModelIndex))->m_hitColModel;

#ifdef PED_SKIN
	// Have to animate a skinned clump because the initial col model is useless
	if (IsClumpSkinned(ped->GetClump()))
	{
#ifdef FIREHEADFIXES
		bUseWorldCoordsForFightStrike = true;
		return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->m_nModelIndex))->AnimatePedColModelSkinnedWorld(ped->m_pRwClump);
#else
		return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->GetModelIndex()))->AnimatePedColModelSkinned(ped->GetClump());
#endif // FIREHEADFIXES
	}
	else
#endif // PED_SKIN
	{
		bUseWorldCoordsForFightStrike = false;
		if (ped->OnGround() || !ped->IsPedHeadAbovePos(-0.3f)) {
			return &CTempColModels::ms_colModelPedGroundHit;
		}
		else {
#ifdef ANIMATE_PED_COL_MODEL
			return CPedModelInfoPS::AnimatePedColModel(((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->GetModelIndex()))->GetHitColModel(),
				RpClumpGetFrame(ped->GetClump()));
#else
			return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->GetModelIndex()))->GetHitColModel();
#endif
		}
	}
}
//#endif

CColModel*
GetFightColModel2(CPedPS *ped)
{
	if(IsClumpSkinned(ped->m_pRwClump)){
		if(ped->m_ePedState == PEDSTATE_FALL || ped->m_ePedState == PEDSTATE_DIE && (ped->bIsPedDieAnimPlaying)){
			bUseWorldCoordsForFight = true;
			return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->m_nModelIndex))->AnimatePedColModelSkinnedWorld(ped->m_pRwClump);
		}else if(ped->m_ePedState == PEDSTATE_DIE || ped->m_ePedState == PEDSTATE_DEAD){
			bUseWorldCoordsForFight = false;
			return &CTempColModels::ms_colModelPedGroundHit;
		}else{
			bUseWorldCoordsForFight = false;
			return &CTempColModels__ms_colModelPed1;
		}
	}
	bUseWorldCoordsForFight = false;
	if(ped->m_ePedState == PEDSTATE_FALL || ped->m_ePedState == PEDSTATE_DIE || ped->m_ePedState == PEDSTATE_DEAD || !ped->IsPedHeadAbovePos(-0.3f))
		return &CTempColModels::ms_colModelPedGroundHit;
#ifdef ANIMATE_PED_COL_MODEL
	return CPedModelInfoPS::AnimatePedColModel(((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->GetModelIndex()))->GetHitColModel(),
		RpClumpGetFrame(ped->GetClump()));
#else
	return ((CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->GetModelIndex()))->GetHitColModel();
#endif
}

void __declspec(naked)
FireMeleeHook2(void)
{
	__asm{
		cmp     bUseWorldCoordsForFight, 0
		jz      fm2_nonskin
		
//fm2_skin:
		mov     eax, dword ptr [esp+0A8h-0A8h]
		mov     edi, dword ptr [esp+0A8h-0A0h]	//ped pos
		mov     esi, dword ptr [eax+40h]
		
		lea     ecx, dword ptr [edx+esi]	//ecx - sphere
		

		fld     dword ptr [ecx+8]
		fsub    st, st(5)                
		fstp    st(2)
		

		fld     dword ptr [ecx+4]
		fsub    dword ptr [esp+0A8h-74h]
		fstp    st(3)
		

		fld     dword ptr [ecx]
		fsub    dword ptr [esp+0A8h-70h]
		fstp    st(4)


		push	0x55CC11
		retn

fm2_nonskin:
		mov     eax, dword ptr [esp+0A8h-0A8h]
		mov     edi, dword ptr [esp+0A8h-0A0h]

		push	0x55CBEB
		retn		
	}
}

void __declspec(naked)
FireMeleeHook(void)
{
	__asm{
		pushad
		push	ebx
		call	GetFightColModel2
		add	    esp,4

		mov     dword ptr [esp+32+0A8h-0A8h], eax //add 32 to avoid pushad stack offset
		//mov     dword ptr [esp+0A8h-0A8h], eax
		
		popad
		
		push	0x55CB10
		retn
	}
}

void __declspec(naked)
FightStrikeHook(void)
{
	__asm{
		
		cmp     bUseWorldCoordsForFightStrike, 0
		jz      fs_nonskin
		
//fs_skin:
		mov     ecx, dword ptr [esp+88h-7Ch]
		mov     eax, dword ptr [esi+40h]

		add     ecx, 34h
		add     eax, edx
		
		fld     dword ptr [eax+8]
		fstp    st(1)
		
		fld     dword ptr [eax+4]
		fstp    st(2)
		
		fld     dword ptr [eax]
		fstp    dword ptr [esp+88h-48h]
		
		push	0x4E9089
		retn
		
fs_nonskin:
		mov     ecx, dword ptr [esp+88h-7Ch]
		mov     eax, dword ptr [esi+40h]
		
		push	0x4E906C
		retn
	}
}

void __declspec(naked)
FightStrike_hook2(void)
{
	_asm{
		// have to clean up floating point shit first
		fcompp
		fstp	st

		pushad
		sub	esp,108
		fsave	[esp]

		push	ebp
		call	GetFightColModel
		add	esp,4
		mov	otherptr, eax

		frstor	[esp]
		add	esp,108
		popad

		mov	esi, otherptr
		push	0x4E9055
		retn
	}
}

// For Burstable tyre mod
CColModel*
GetPedColModel(CPedPS *ped)
{
	return ped->GetColModel();
}

void CSpecialFX__Update_Patch()
{
	if(IsClumpSkinned(FindPlayerPed()->m_pRwClump)){
		int pedid = CPools::GetPedRef((CPedPS*)FindPlayerPed());
		
		RpAtomic *atomic = weaponAtomics[pedid].m_pAtomic;
		if (atomic)
			LookForBatCB((RwObject*)atomic, (void *)CModelInfo::GetModelInfo(MODEL_BASEBALL_BAT));
	}else
		RwFrameForAllObjects(FindPlayerPed()->m_apFrames[PED_HANDR]->m_pFrame, LookForBatCB, (void*)CModelInfo::GetModelInfo(MODEL_BASEBALL_BAT));
}


void
CPedPS::RemoveBodyPart(int m_nNodeId, bool unk)
{
	if(m_apFrames[m_nNodeId]->m_pFrame == NULL){
		printf("Trying to remove ped component");
		return;
	}

	if(!CGame::nastyGame)
		return;

	CVector point(0.0f, 0.0f, 0.0f);

	if(!IsClumpSkinned(GetClump())){
		if(m_nNodeId != PED_HEAD)
			SpawnFlyingComponent(m_nNodeId, unk);
	
		RecurseFrameChildrenVisibilityCB(m_apFrames[m_nNodeId]->m_pFrame, NULL);
	
		for(RwFrame *f = m_apFrames[m_nNodeId]->m_pFrame; f; f = (RwFrame *)f->object.parent)
			RwV3dTransformPoints((RwV3d*)&point, (RwV3d*)&point, 1, &f->modelling);
	}else
		m_PedIK.GetComponentPosition(*(RwV3d*)&point, m_nNodeId);

	if(GetIsOnScreen()){
		CParticle::AddParticle(PARTICLE_TEST, point, CVector(0.0f, 0.0f, 0.0f), 0, 0.1f, 0, 0, 0, 0);

		for(int i = 0; i < 16; i++)
			CParticle::AddParticle(PARTICLE_BLOOD_SMALL, point, CVector(0.0f, 0.0f, 0.03f), 0, 0.0f, 0, 0, 0, 0);
	}

	bBodyPartJustCameOff = true;
	m_nBodyPartBleeding = m_nNodeId;
}

CVector CPedPS::GetNodePosition(int32 node)
{
#ifdef PED_SKIN
	if (IsClumpSkinned(GetClump())) {
		RwV3d pos = { 0.0f, 0.0f, 0.0f };
		RpHAnimHierarchy* hier = GetAnimHierarchyFromSkinClump(GetClump());
		int32 idx = RpHAnimIDGetIndexPS(hier, m_apFrames[node]->m_nNodeId);
		RwMatrix* mats = RpHAnimHierarchyGetMatrixArrayPS(hier);
		// this is just stupid
		//RwV3dTransformPoints(&pos, &pos, 1, &mats[idx]);
		pos = mats[idx].pos;
		return pos;
	}
	else
#endif
	{
		RwMatrix mat;
		CPedIK::GetWorldMatrix(m_apFrames[node]->m_pFrame, &mat);
		return mat.pos;
	}
}

void CPedPS::TransformToNode(CVector& pos, int32 node)
{
#ifdef PED_SKIN
	if (IsClumpSkinned(GetClump())) {
		RpHAnimHierarchy* hier = GetAnimHierarchyFromSkinClump(GetClump());
		int32 idx = RpHAnimIDGetIndexPS(hier, m_apFrames[node]->m_nNodeId);
		RwMatrix* mats = RpHAnimHierarchyGetMatrixArrayPS(hier);
		RwV3dTransformPoints(&pos, &pos, 1, &mats[idx]);
	}
	else
#endif
	{
		RwFrame* frame;
		for (frame = m_apFrames[node]->m_pFrame; frame; frame = RwFrameGetParent(frame))
			RwV3dTransformPoints(&pos, &pos, 1, RwFrameGetMatrix(frame));
	}
}

void CPedPS::SizeHead()
{
	if (bBodyPartJustCameOff && m_nBodyPartBleeding == PED_HEAD) {
		// scale head to 0 if shot off
		RpHAnimHierarchy* hier = GetAnimHierarchyFromSkinClump(GetClump());
		int32 idx = RpHAnimIDGetIndexPS(hier, ConvertPedNode2BoneTag(PED_HEAD));
		RwMatrix* head = &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx];
		RwV3d zero = { 0.0f, 0.0f, 0.0f };
		RwMatrixScale(head, &zero, rwCOMBINEPRECONCAT);
	}
	/*
	#define ARRAY_SIZE(array)               (sizeof(array) / sizeof(array[0]))
	if ( ((unsigned char)bfFlagsC >> 5) & 1
		&& byteBodyPartBleeding == PED_Shead
		|| byteBodyPartBleeding == PED_Supperlegr
		|| byteBodyPartBleeding == PED_Supperlegl
		|| byteBodyPartBleeding == PED_Supperarmr
		|| byteBodyPartBleeding == PED_Supperarml )
	{
		static int head[] = { BONE_Shead };

		static int armL[] = { BONE_SLhand, BONE_Supperarml, BONE_Slowerarml };
		static int armR[] = { BONE_SRhand, BONE_Supperarmr, BONE_Slowerarmr };

		static int legl[] = { BONE_Sfootl, BONE_Supperlegl, BONE_Slowerlegl };
		static int legr[] = { BONE_Sfootr, BONE_Supperlegr, BONE_Slowerlegr };

		struct bodypartgroup
		{
			int num;
			int *array;
		} g[] =
		{
			{ 0, NULL },
			{ 0, NULL },
			{ ARRAY_SIZE(head), head },
			{ ARRAY_SIZE(armL), armL },
			{ ARRAY_SIZE(armR), armR },
			{ ARRAY_SIZE(armL), armL },
			{ ARRAY_SIZE(armR), armR },
			{ ARRAY_SIZE(legl), legl },
			{ ARRAY_SIZE(legr), legr },
			{ ARRAY_SIZE(legl), legl },
			{ ARRAY_SIZE(legr), legr },
			{ ARRAY_SIZE(legr), legr },
			{ ARRAY_SIZE(legl), legl }
		};


		for ( int i = 0; i < g[byteBodyPartBleeding].num; i++ )
		{
			RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(clump);
			int bonetag = g[byteBodyPartBleeding].array[i];
			RwUInt32 index = RpHAnimIDGetIndexPS(hier, bonetag);
			RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArrayPS(hier);
			RwV3d scale = { 0.0f, 0.0f, 0.0f };
			RwMatrixScale(&pMatrix[index], &scale, rwCOMBINEPRECONCAT);
		}
	}
	#undef ARRAY_SIZE
	*/
}

PedNode CPedPS::GetFightMoveNode() const
{
	if (bLC01)
	{
		switch (m_nCurFightMove) {
		case 1: case 5: return PED_HANDL; // A1 A3
		case 7: case 8: case 12: return PED_FOOTR; // B2 B3 Ground
		case 6: return PED_HEAD; // B1
		}
		return PED_HANDR;
	}
	else
	{
		switch (m_nCurFightMove) {
		case FIGHTMOVE_STDPUNCH:
		case FIGHTMOVE_PUNCHHOOK:
		case FIGHTMOVE_BODYBLOW:
			return PED_HANDR;
			break;
		case FIGHTMOVE_IDLE:
		case FIGHTMOVE_SHUFFLE_F:
			break;
		case FIGHTMOVE_KNEE:
			return PED_LOWERLEGR;
			break;
		case FIGHTMOVE_HEADBUTT:
			return PED_HEAD;
			break;
		case FIGHTMOVE_PUNCHJAB:
			return PED_HANDL;
			break;
		case FIGHTMOVE_KICK:
		case FIGHTMOVE_LONGKICK:
		case FIGHTMOVE_ROUNDHOUSE:
		case FIGHTMOVE_GROUNDKICK:
			return PED_FOOTR;
			break;
		}
	}

	return PED_HEAD;
}

void CPlayerPedPS::ProcessControlEx(void)
{
	CPlayerPed__ProcessControl((CPlayerPed*)this);

	// Update HAnim in first person mode
	if (!bIsVisible && IsClumpSkinned(GetClump()))
		UpdateRpHAnim();
}

static bool32 setCurrentAnim(RpHAnimHierarchy* animI, RpHAnimAnimation* anim)
{
	RwInt32 totalSize = anim->interpInfo->keyFrameSize * animI->numNodes;
	RwUInt8* frames = (RwUInt8*)anim->pFrames;
	RwUInt8* buffer = (RwUInt8*)animI + 0x5C;

	animI->keyFrameToMatrixCB = anim->interpInfo->keyFrameToMatrixCB;
	animI->keyFrameBlendCB = anim->interpInfo->keyFrameBlendCB;
	animI->keyFrameInterpolateCB = anim->interpInfo->keyFrameInterpolateCB;
	animI->keyFrameAddCB = anim->interpInfo->keyFrameAddCB;

	animI->pCurrentAnim = anim;
	animI->currentTime = 0.0f;
	animI->currentKeyFrameSize = anim->interpInfo->keyFrameSize;

	// Copy prev = current = frame[0], next = frame[1]
	memcpy(buffer, frames, totalSize); // prev
	memcpy(buffer + totalSize, frames, totalSize); // current
	memcpy(buffer + (totalSize * 2), frames + anim->interpInfo->keyFrameSize, totalSize); // next

	animI->pNextFrame = frames + (totalSize * 2);

	return TRUE;
}

void
pedhooks(void)
{
	//InjectHook(0x5B1200, setCurrentAnim, PATCH_JUMP);

	//InjectHook(0x4C52A0, &CPedPS::SetModelIndex, PATCH_JUMP);
	static auto CPed__SetModelIndex_ColModel = safetyhook::create_mid(0x4C5321, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebx;
			CPedModelInfoPS* modelInfo = (CPedModelInfoPS*)CModelInfo::GetModelInfo(ped->m_nModelIndex);
			assert(modelInfo);
			if (modelInfo->GetHitColModel() == nil)
				modelInfo->CreateHitColModelSkinned(ped->m_pRwClump);
		});

	// call to CEntity::Render() in CPed::Render
	InjectHook(0x4CF8F0, &CPedPS::AddWeaponModel, PATCH_JUMP);
	InjectHook(0x4CF980, &CPedPS::RemoveWeaponModel, PATCH_JUMP);
	InjectHook(0x4EB670, &CPedPS::IsPedHeadAbovePos, PATCH_JUMP);
	InjectHook(0x4EB5C0, &CPedPS::DoesLOSBulletHitPed, PATCH_JUMP);

	plugin::Events::pedRenderEvent.before += [](CPed* ped) // moved from PreRender
		{
			CPedPS* pedPS = (CPedPS*)ped;

			if (IsClumpSkinned(pedPS->GetClump())) {
				pedPS->UpdateRpHAnim(); // !!!

				if (pedPS->bBodyPartJustCameOff && pedPS->m_nBodyPartBleeding == PED_HEAD) {
					// scale head to 0 if shot off
					pedPS->SizeHead();
				}
			}
		};
	plugin::Events::pedRenderEvent.after += [](CPed* ped)
		{
			((CPedPS*)ped)->RenderEx();
		};

	//static auto CPed__PreRender_Head = safetyhook::create_mid(0x4CFE12, +[](SafetyHookContext& regs)
	//	{
	//		CPedPS* ped = (CPedPS*)regs.ecx;
	//		
	//		if (IsClumpSkinned(ped->GetClump())) {
	//			ped->UpdateRpHAnim();

	//			if (ped->bBodyPartJustCameOff && ped->m_nBodyPartBleeding == PED_HEAD) {
	//				// scale head to 0 if shot off
	//				ped->SizeHead();
	//			}
	//		}
	//	});
	static auto CPed__PreRender_BloodPos = safetyhook::create_mid(0x4CFED6, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.eax;
			CVector& bloodPos = *(CVector*)(regs.esp + 36);

			ped->TransformToNode(bloodPos, ped->m_nBodyPartBleeding);
		});

	//InjectHook(0x4CFE17, cped_prerender_hook1, PATCH_JUMP);
	//InjectHook(0x4CFE92, cped_prerender_hook2, PATCH_JUMP);

	static auto CPed__CalculateNewVelocity_Legs = safetyhook::create_mid(0x4C788F, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebx;
			LimbOrientation& newUpperLegs = *(LimbOrientation*)(regs.esp + 48);

			if(IsClumpSkinned(ped->GetClump())){
/*
				// this looks shit
				newUpperLegs.pitch = 0.0f;
				RwV3d axis = { -1.0f, 0.0f, 0.0f };
				RtQuatRotatePS(&m_pFrames[PED_UPPERLEGL]->hanimFrame->q, &axis, RADTODEG(newUpperLegs.yaw), rwCOMBINEPRECONCAT);
				RtQuatRotatePS(&m_pFrames[PED_UPPERLEGR]->hanimFrame->q, &axis, RADTODEG(newUpperLegs.yaw), rwCOMBINEPRECONCAT);
*/
				newUpperLegs.m_fPitch = 0.1f;
				RwV3d Xaxis = { 1.0f, 0.0f, 0.0f };
				RwV3d Zaxis = { 0.0f, 0.0f, 1.0f };
				RtQuatRotatePS(&ped->m_apFrames[PED_UPPERLEGL]->m_pAnimFrame->q, &Zaxis, RADTODEG(newUpperLegs.m_fPitch), rwCOMBINEPOSTCONCAT);
				RtQuatRotatePS(&ped->m_apFrames[PED_UPPERLEGL]->m_pAnimFrame->q, &Xaxis, RADTODEG(newUpperLegs.m_fYaw), rwCOMBINEPOSTCONCAT);
				RtQuatRotatePS(&ped->m_apFrames[PED_UPPERLEGR]->m_pAnimFrame->q, &Zaxis, RADTODEG(newUpperLegs.m_fPitch), rwCOMBINEPOSTCONCAT);
				RtQuatRotatePS(&ped->m_apFrames[PED_UPPERLEGR]->m_pAnimFrame->q, &Xaxis, RADTODEG(newUpperLegs.m_fYaw), rwCOMBINEPOSTCONCAT);
				ped->bDontAcceptIKLookAts = true;

				regs.eip = 0x4C78C7;
			}
		});
	//InjectHook(0x4C788B, CalculateNewVelocity_hook, PATCH_JUMP);

	static auto CPed__PlayFootSteps_L = safetyhook::create_mid(0x4CC829, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebx;
			CVector& footPos = *(CVector*)(regs.esp + 24);
			if (IsClumpSkinned(ped->GetClump())) {
				ped->TransformToNode(footPos, PED_FOOTL);
				regs.eip = 0x4CC855;
			}
		});
	//InjectHook(0x4CC811, PlayFootSteps_hook1, PATCH_JUMP);
	static auto CPed__PlayFootSteps_R = safetyhook::create_mid(0x4CCA13, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebx;
			CVector& footPos = *(CVector*)(regs.esp + 60);
			if (IsClumpSkinned(ped->GetClump())) {
				ped->TransformToNode(footPos, PED_FOOTR);
				regs.eip = 0x4CCA3F;
			}
		});
	//InjectHook(0x4CC9FB, PlayFootSteps_hook2, PATCH_JUMP);

	static auto CPed__FinishLaunchCB_FootprintL = safetyhook::create_mid(0x4D7818, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebp;
			CVector& bloodPos = *(CVector*)(regs.esp + 72);
			if (IsClumpSkinned(ped->GetClump())) {
				ped->TransformToNode(bloodPos, PED_FOOTL);
				regs.eip = 0x4D7837;
			}
		});
	//InjectHook(0x4D7818, FinishLaunchCB_hook1, PATCH_JUMP);
	static auto CPed__FinishLaunchCB_FootprintR = safetyhook::create_mid(0x4D7970, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebp;
			CVector& bloodPos = *(CVector*)(regs.esp + 72);
			if (IsClumpSkinned(ped->GetClump())) {
				ped->TransformToNode(bloodPos, PED_FOOTR);
				regs.eip = 0x4D798F;
			}
		});
	//InjectHook(0x4D7970, FinishLaunchCB_hook2, PATCH_JUMP);
	static auto CPed__Attack_Shotgun = safetyhook::create_mid(0x4E70BC, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebx;
			CVector& firePos = *(CVector*)(regs.esp + 56);
			if (IsClumpSkinned(ped->GetClump())) {
				ped->TransformToNode(firePos, PED_HANDR);
				regs.eip = 0x4E70F1;
			}
		});
	//InjectHook(0x4E70AE, Attack_hook1, PATCH_JUMP);
	static auto CPed__Attack_OneHanded = safetyhook::create_mid(0x4E6E81, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebx;
			CVector& firePos = *(CVector*)(regs.esp + 44);
			CAnimBlendAssociation* weaponAnimAssoc = (CAnimBlendAssociation*)regs.ebp;
			if (IsClumpSkinned(ped->GetClump())) {
				ped->TransformToNode(firePos, weaponAnimAssoc->m_nAnimID == ANIM_MAN_KICK_FLOOR ? PED_FOOTR : PED_HANDR);
				regs.eip = 0x4E6EA0;
			}
		});
	//InjectHook(0x4E6E81, Attack_hook2, PATCH_JUMP);	// one handed weapons

	plugin::Events::initScriptsEvent.after += []()
		{
			// need original patch for stories anims cleo compability

			if (!bLC01 && CTheScripts::pActiveScripts) {
				for (CRunningScript* sc = CTheScripts::pActiveScripts; sc; sc = sc->m_pNext) {
					if (!stricmp(sc->m_szName, "III.Sto")) {
						bStoriesAnims = true;
						break;
					}
				}
			}

			if (bStoriesAnims)
			{
#if DEBUG
				MessageBox(NULL, "III.StoriesAnims does not work in iii_anim debug mode", "Error", MB_ICONERROR | MB_OK);
				abort();
#endif
				InjectHook(0x4E8026, Fight_hook, PATCH_JUMP);
			}
			else
			{
				static auto CPed__Fight_Move = safetyhook::create_mid(0x4E8026, +[](SafetyHookContext& regs)
					{
						CPedPS* ped = (CPedPS*)regs.ebp;
						CVector& touchingNodePos = *(CVector*)(regs.esp + 108);
						//touchingNodePos = CVector(0);
						if (IsClumpSkinned(ped->GetClump())) {

							PedNode node = ped->GetFightMoveNode();
							ped->TransformToNode(touchingNodePos, node);
							regs.ebx = 0;
							regs.eip = 0x4E8BE8;
						}
					});
			}
		};

	static auto CPed__StartFightDefend_BloodPos = safetyhook::create_mid(0x4E781A, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebp;
			RwMatrix& mat = *(RwMatrix*)(regs.esp + 16);
			if (IsClumpSkinned(ped->GetClump())) {

				CVector headPos = ped->GetNodePosition(PED_HEAD);
				for (int i = 0; i < 4; ++i) {
					CVector bloodDir(0.0f, 0.0f, 0.1f);
					CVector bloodPos = headPos - 0.2f * ped->GetForward();
					CParticle::AddParticle(PARTICLE_BLOOD, bloodPos, bloodDir, nil, 0.0f, 0, 0, 0, 0);
				}
				regs.eip = 0x4E78E4;
			}
		});
	//InjectHook(0x4E781A, StartFightDefend_hook, PATCH_JUMP);
	static auto CCopPed__CopAI_Attack = safetyhook::create_mid(0x4C1FF0, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebx;
			CVector& gunPos = *(CVector*)(regs.esp + 48);
			if (IsClumpSkinned(ped->GetClump())) {

				ped->TransformToNode(gunPos, PED_HANDR);
				regs.eip = 0x4C201F;
			}
		});
	//InjectHook(0x4C1FF0, CopAI_hook, PATCH_JUMP);

	CPlayerPed__ProcessControl = ((ProcessControl_t*)0x5FA500)[8]; // CPlayerPed vTable
	injector::WriteMemory(0x5FA500 + (8 * sizeof(uintptr)), &CPlayerPedPS::ProcessControlEx, true);

	//InjectHook(0x4EF7EA, &CPedPS::ctor);
	//InjectHook(0x4C2E4D, &CPedPS::ctor);
	//InjectHook(0x4C11BE, &CPedPS::ctor);
	//InjectHook(0x4BFF3D, &CPedPS::ctor);
	plugin::Events::pedCtorEvent.before += [](CPed* ped)
		{
			weaponAtomics[CPools::GetPedRef(ped)] = CWeaponAtomicData();
		};
	plugin::Events::pedDtorEvent.before += [](CPed* ped)
		{
			ped->ClearWeapons(); // same as VC
			weaponAtomics.erase(CPools::GetPedRef(ped));
		};

	// not CPed but what the hell

	static auto CWeapon_FireInstantHit = safetyhook::create_mid(0x55D80C, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebp;
			CVector& target = *(CVector*)(regs.esp + 132);
			if (IsClumpSkinned(ped->GetClump())) {

				ped->TransformToNode(target, PED_HANDR);
				regs.eip = 0x55D838;
			}
		});
	//InjectHook(0x55D813, FireInstantHit_hook, PATCH_JUMP);

	// We *have* to animate the hit colmodel because
	// the initial bone positions at creation are wrong!
	// redirect two short jumps to alignment bytes and insert jump there

	static auto CWorld__ProcessLineOfSightSectorList_ColModel = safetyhook::create_mid(0x4B0D42, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebp;
			//bool& deadPeds = *(bool*)(regs.esp);

			regs.edx = (uintptr)GetPedColModel(ped);
			regs.eip = 0x4B0D77;
		});
	//InjectHook(0x4B0D42, ProcessLineOfSightSectorList_hook2, PATCH_JUMP);

	//static auto CPed_FightStrike_ColModel = safetyhook::create_mid(0x4E9057, +[](SafetyHookContext& regs)
	//	{
	//		CPedPS* ped = (CPedPS*)regs.ebp;
	//		CPedPS* nearPed = *(CPedPS**)(regs.esp + 12);

	//		regs.esi = (uintptr)GetFightColModel(nearPed);
	//	});
	//InjectHook(0x4E900C, FightStrike_hook2, PATCH_JUMP);

#ifdef FIREHEADFIXES
	//VC stuff
	/*************************************************/
	static auto CPed_FightStrike_VC = safetyhook::create_mid(0x4E8FB1, +[](SafetyHookContext& regs)
		{
			FpuGuard fpu;
			CPedPS* ped = (CPedPS*)regs.ebp;
			CPedPS* nearPed = *(CPedPS**)(regs.esp + 12);
			//if (!IsClumpSkinned(nearPed->GetClump()))
			//	return;

			CVector& touchedNodePos = *(CVector*)(regs.ebx);
			float& maxDistanceToBeat = *(float*)(regs.esp + 48);
			CVector& attackDistance = *(CVector*)(regs.esp + 64);
			bool& pedFound = *(bool*)(regs.esp + 20);
			uint8& closestPedPiece = *(uint8*)(regs.esp + 32);
			
			float radius = tFightMoves[ped->m_nCurFightMove].m_fStrikeRadius;
			CVector nearPedCentre;

			// Have to animate a skinned clump because the initial col model is useless
			CColModel* hisCol = GetFightColModel(nearPed);

			nearPed->GetBoundCentre(nearPedCentre);
			CVector potentialAttackDistance = nearPedCentre - touchedNodePos;

			// He can beat us
			if (sq(maxDistanceToBeat) > potentialAttackDistance.MagnitudeSqr()) {
				
				for (int j = 0; j < hisCol->m_nNumOfSpheres; j++) {
					if (bUseWorldCoordsForFightStrike)
						attackDistance = hisCol->m_pSpheres[j].m_vecCenter;
					else
						attackDistance = nearPed->GetPosition() + hisCol->m_pSpheres[j].m_vecCenter;

					attackDistance -= touchedNodePos;
					CColSphere *hisPieces = hisCol->m_pSpheres;
					maxDistanceToBeat = hisPieces[j].m_fRadius + radius;

					// We can beat him too
					if (sq(maxDistanceToBeat) > attackDistance.MagnitudeSqr()) {
						//FightHitPed(nearPed, touchedNodePos, attackDistance, hisPieces[j].piece);
						pedFound = 1;
						closestPedPiece = (ePedPieceTypes)hisPieces[j].m_surface.flag;
						break;
					}
				}
			}
			regs.eip = 0x4E9131;
		});
	//InjectHook(0x4E9065, FightStrikeHook, PATCH_JUMP);

	static auto CWeapon__FireMelee_VC = safetyhook::create_mid(0x55CAE5, +[](SafetyHookContext& regs)
	{
		CPedPS* ped = (CPedPS*)regs.ebx;
		CColModel*& colModel = *(CColModel**)(regs.esp);
		colModel = GetFightColModel2(ped);
		CColModel*& colModel2 = *(CColModel**)(regs.esp);
		assert(colModel == colModel2);

		//regs.esi = (uintptr)GetFightColModel(nearPed);
		regs.eip = 0x55CB10;
	});
	//InjectHook(0x55CADE, FireMeleeHook, PATCH_JUMP);

	injector::MakeRangedNOP(0x55CBC7, 0x55CBCD); // removed sqr check
	static auto CWeapon__FireMelee_VC2 = safetyhook::create_mid(0x55CC44, +[](SafetyHookContext& regs)
		{
			FpuGuard fpu;
			CColModel* victimPedCol = *(CColModel**)(regs.esp);
			CPedPS* ped = (CPedPS*)regs.ebx;
			CWeaponInfo* info = (CWeaponInfo*)(regs.ebp);
			CVector& victimPedPos = ped->GetPosition();
			float& collisionDistX = *(float*)(regs.esp + 76);
			float& collisionDistY = *(float*)(regs.esp + 80);
			float& collisionDistZ = *(float*)(regs.esp + 84);
			CVector& fireSource = **(CVector**)(regs.esp + 176);

			CColModel* col = GetFightColModel2(ped);
			assert(victimPedCol == col);

			CVector collisionDist = CVector(collisionDistX, collisionDistY, collisionDistZ);
			int32 s = 0;
			while (s < victimPedCol->m_nNumOfSpheres)
			{
				CColSphere* sphere = &victimPedCol->m_pSpheres[s];

				if (bUseWorldCoordsForFight)
					collisionDist = sphere->m_vecCenter - fireSource;
				else
					collisionDist = victimPedPos + sphere->m_vecCenter - fireSource;
				collisionDistX = collisionDist.x; collisionDistY = collisionDist.y; collisionDistZ = collisionDist.z;
				
				if (SQR(sphere->m_fRadius + info->m_fRadius) > collisionDist.MagnitudeSqr())
				{
					regs.ecx = (uintptr)sphere;
					regs.eip = 0x55CC49;
					return;
				}
				s++;
			}

			regs.eip = 0x55CC62;

		});
	//InjectHook(0x55CBE4, FireMeleeHook2, PATCH_JUMP);
	/*************************************************/
#endif

#ifdef FIX_BUGS
	// extend headbutt move because it's often not registered with skinned peds
	static auto CPed__Fight_HeadbuttHack = safetyhook::create_mid(0x4E80B5, +[](SafetyHookContext& regs)
		{
			CPedPS* ped = (CPedPS*)regs.ebp;
			CVector& touchingNodePos = *(CVector*)(regs.esp + 108);
			if (!bLC01 && IsClumpSkinned(ped->GetClump())) {
				if (ped->m_nCurFightMove == FIGHTMOVE_HEADBUTT)
					touchingNodePos += 0.3f * ped->GetForward();
			}
		});
#endif

	InjectHook(0x4EAEE0, &CPedPS::RemoveBodyPart, PATCH_JUMP);



	//MemoryVP::Patch<BYTE>(0x55D2E0, 0xCC);	// CWeapon::FireInstantHit	done
	//MemoryVP::Patch<BYTE>(0x4EB5C0, 0xCC);	// CPed::DoesLOSBulletHitPed	done
	//MemoryVP::Patch<BYTE>(0x4EB670, 0xCC);	// CPed::IsPedHeadAbovePos	done
//	MemoryVP::Patch<BYTE>(0x4E7780, 0xCC);	// CPed::StartFightDefend
	//MemoryVP::Patch<BYTE>(0x4E8EC0, 0xCC);	// CPed::FightStrike		done
	//MemoryVP::Patch<BYTE>(0x4E7EE0, 0xCC);	// CPed::Fight			done
	//MemoryVP::Patch<BYTE>(0x4E6BA0, 0xCC);	// CPed::Attack			done
	//MemoryVP::Patch<BYTE>(0x4C73F0, 0xCC);	// CPed::CalculateNewVelocity	done
	//MemoryVP::Patch<BYTE>(0x4CC6C0, 0xCC);	// CPed::PlayFootSteps		done
	//MemoryVP::Patch<BYTE>(0x4D7490, 0xCC);	// CPed::FinishLaunchCB		done
}
