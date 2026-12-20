#include "iii_anim.h"
#include "CCutsceneMgr.h"

HMODULE dllModule, hDummyHandle;

WRAPPER void *RwMallocAlign(uint, int) { EAXJMP(0x526FD0); }
WRAPPER void RwFreeAlign(void*) { EAXJMP(0x527000); }
WRAPPER void gtadelete(void*) { EAXJMP(0x5A07E0); }
WRAPPER void *gta_nw(int) { EAXJMP(0x5A0690); }

static char *charclasses = (char*)0x618370;
static char *charset = (char*)0x618470;

uint8_t nNumAnimGroups = 25;

extern "C" __declspec(dllexport) uint8_t GetNumAnimGroups() {
	return nNumAnimGroups;
}
extern "C" __declspec(dllexport) void SetNumAnimGroups(uint8_t value) {
	nNumAnimGroups = value;
}

int
gtastrcmp(const char *s1, const char *s2)
{
	char c1, c2;
	while(*s1){
		c1 = charclasses[*s1] & 0x40 ? *s1++ - 0x20 : *s1++;
		c2 = charclasses[*s2] & 0x40 ? *s2++ - 0x20 : *s2++;
		if(c1 != c2)
			return 1;
	}
	return *s2 != '\0';
}

int
lcstrcmp(const char *s1, const char *s2)
{
	int c1, c2;
	do{
		c1 = *s1 == -1 ? -1 : charset[*s1];
		c2 = *s2 == -1 ? -1 : charset[*s2];
		if(c1 < c2)
			return -1;
		if(c1 > c2)
			return 1;
		s1++;
		s2++;
	}while(c1);
	return 0;
}

bool faststrcmp(const char* str1, const char* str2)
{
	for (; *str1; str1++, str2++) {
		if (*str1 != *str2)
			return true;
	}
	return *str2 != '\0';
}

bool faststrncmp(const char* str1, const char* str2, uint32 count)
{
	for (uint32 i = 0; *str1 && i < count; str1++, str2++, i++) {
		if (*str1 != *str2)
			return true;
	}
	return false;
}

bool faststricmp(const char* str1, const char* str2)
{
	for (; *str1; str1++, str2++) {
#ifndef ASCII_STRCMP
		if (toupper(*str1) != toupper(*str2))
#else
		if (__ascii_toupper(*str1) != __ascii_toupper(*str2))
#endif
			return true;
	}
	return *str2 != '\0';
}

static RpAtomic*
isSkinnedCb(RpAtomic *atomic, void *data)
{
	assert(atomic->geometry->object.type == rpGEOMETRY);
	RpAtomic** pAtomic = (RpAtomic**)data;
	if (*pAtomic)
		return nil;	// already found one
	if (RpSkinGeometryGetSkin(RpAtomicGetGeometry(atomic)))
		*pAtomic = atomic;	// we could just return nil here directly...
	return atomic;
}

RpAtomic*
IsClumpSkinned(RpClump *c)
{
	assert(c->object.type == rpCLUMP);
	RpAtomic* atomic = nil;
	RpClumpForAllAtomics(c, isSkinnedCb, &atomic);
	return atomic;
}

bool IsPedModel(int modelId)
{
	// maybe this should include cutscene ped objects too
	for (int32 i = 0; i < CModelInfo::ms_modelInfoCount; ++i) {
		CBaseModelInfo* mi = CModelInfo::GetModelInfo(i);
		if (mi && i == modelId && mi->GetModelType() == MODEL_INFO_PED)
			return true;
	}
	return false;
}

RpAtomic* AtomicRemoveAnimFromSkinCBPS(RpAtomic* atomic, void*)
{
	if (RpSkinGeometryGetSkin(RpAtomicGetGeometry(atomic))) {
		RpHAnimHierarchy* hier = RpSkinAtomicGetHAnimHierarchy(atomic);
		if (hier && hier->pCurrentAnim) {
			RpHAnimAnimationDestroy(hier->pCurrentAnim);
			hier->pCurrentAnim = nil;
		}
	}
	return atomic;
}

void
dumpAnimGroups(void)
{
	FILE *f;
	f = fopen("animgrp_iii.txt", "wb");
	for(int i = 0; i < nNumAnimGroups; i++){
		AnimAssocDefinitionPS *def = &CAnimManagerPS::ms_aAnimAssocDefinitions[i];
		fprintf(f, "%s %s %d %d\n", def->name, def->blockName, def->modelIndex, def->numAnims);
		for(int j = 0; j < def->numAnims; j++)
			fprintf(f, "\t%d %s %x\n", def->animDescs[j].animId, def->animNames[j], def->animDescs[j].flags);
	}
	fclose(f);
}

bool bLC01 = false;
bool bStoriesAnims = false;

void AttachRimPipeToRwObject_dummy(RwObject*){}
void (*AttachRimPipeToRwObject)(RwObject *obj) = AttachRimPipeToRwObject_dummy;

typedef CColModel *(*t_GetPedColModel)(CPedPS *ped);
t_GetPedColModel Original_GetPedColModel;
CColModel *GetPedColModel(CPedPS *ped);

static inline plugin::CdeclEvent <plugin::AddressListMulti<0x48C43C, GAME_10EN, plugin::H_CALL>, plugin::PRIORITY_AFTER, plugin::ArgPickNone, void()> shutdownModelInfoEvent;

void
InitialiseGame_hook(void)
{
	CModelInfoPS::ms_pedModelStore.numElements = 0;

	HMODULE sky = GetModuleHandleA("skygfx.dll");
	if(sky == NULL) sky = GetModuleHandleA("skygfx.asi");
	if(sky){
		AttachRimPipeToRwObject = (void (*)(RwObject*))GetProcAddress(sky, "AttachRimPipeToRwObject");
		if(AttachRimPipeToRwObject == NULL)
			AttachRimPipeToRwObject = AttachRimPipeToRwObject_dummy;
	}
	HMODULE tyres = GetModuleHandleA("IIIBurstableTyres.dll");
	if(tyres == NULL) tyres = GetModuleHandleA("IIIBurstableTyres.asi");
	if(tyres){
		void (*Set_GetPedColModel_CallBack)(t_GetPedColModel) = (void (*)(t_GetPedColModel))GetProcAddress(tyres, "?Set_GetPedColModel_CallBack@BurstableTyres@@YAXP6APAVCColModel@@PAVCPed@@@Z@Z");
		if(Set_GetPedColModel_CallBack)
			Set_GetPedColModel_CallBack(GetPedColModel);
	}

	bLC01 = GetModuleHandleA("LC01.Core.asi") != NULL;
}

RwCamera *&pRwCamera = *(RwCamera**)0x72676C;


void __declspec(naked)
cutscene_copyanimation_hook(void)
{
	_asm{	
		mov	eax,[esp+4]
		push	ebx	// clump in ebx
		push	eax	// name from stack
		// this in ecx
		call	CAnimBlendAssocGroupPS::CopyAnimationForClump
		retn	4
	}
}

void
patch10(void)
{
	// Fail if RenderWare has already been started
	if(pRwCamera){
		MessageBox(NULL, "iii_anim cannot be loaded by the default Mss32 ASI loader.\nUse another ASI loader.", "Error", MB_ICONERROR | MB_OK);
		return;
	}

	InjectHook(0x401000, &CAnimBlendAssocGroupPS::ctor, PATCH_JUMP);
	InjectHook(0x401130, static_cast<void(CAnimBlendAssocGroupPS::*)(const char*)>(&CAnimBlendAssocGroupPS::CreateAssociations), PATCH_JUMP);
	InjectHook(0x401220, static_cast<void(CAnimBlendAssocGroupPS::*)(const char *name, RpClump *clump, const char **names, int numAnims)>(&CAnimBlendAssocGroupPS::CreateAssociations), PATCH_JUMP);
	InjectHook(0x4012D0, &CAnimBlendAssocGroupPS::dtor, PATCH_JUMP);
	InjectHook(0x401300, static_cast<CAnimBlendAssociationPS*(CAnimBlendAssocGroupPS::*)(const char*)>(&CAnimBlendAssocGroupPS::GetAnimation), PATCH_JUMP);
	InjectHook(0x4013D0, static_cast<CAnimBlendAssociationPS*(CAnimBlendAssocGroupPS::*)(uint)>(&CAnimBlendAssocGroupPS::GetAnimation), PATCH_JUMP);
	InjectHook(0x4013E0, static_cast<CAnimBlendAssociationPS*(CAnimBlendAssocGroupPS::*)(const char*)>(&CAnimBlendAssocGroupPS::CopyAnimation), PATCH_JUMP);
	InjectHook(0x401420, static_cast<CAnimBlendAssociationPS*(CAnimBlendAssocGroupPS::*)(uint)>(&CAnimBlendAssocGroupPS::CopyAnimation), PATCH_JUMP);

	InjectHook(0x401460, &CAnimBlendAssociationPS::ctor, PATCH_JUMP);
	InjectHook(0x401520, &CAnimBlendAssociationPS::dtor, PATCH_JUMP);
	InjectHook(0x401560, static_cast<void(CAnimBlendAssociationPS::*)(RpClump *clump, CAnimBlendHierarchyPS *anim)>(&CAnimBlendAssociationPS::Init), PATCH_JUMP);
	InjectHook(0x401620, static_cast<void(CAnimBlendAssociationPS::*)(CAnimBlendAssociationPS&)>(&CAnimBlendAssociationPS::Init), PATCH_JUMP);
	InjectHook(0x4016A0, &CAnimBlendAssociationPS::AllocateAnimBlendNodeArray, PATCH_JUMP);
	InjectHook(0x4016F0, &CAnimBlendAssociationPS::FreeAnimBlendNodeArray, PATCH_JUMP);
	InjectHook(0x401700, &CAnimBlendAssociationPS::SetCurrentTime, PATCH_JUMP);
	InjectHook(0x401780, &CAnimBlendAssociationPS::SyncAnimation, PATCH_JUMP);
	InjectHook(0x4017B0, &CAnimBlendAssociationPS::GetNode, PATCH_JUMP);
	InjectHook(0x4017D0, &CAnimBlendAssociationPS::Start, PATCH_JUMP);
	InjectHook(0x4017E0, &CAnimBlendAssociationPS::SetBlend, PATCH_JUMP);
	InjectHook(0x401800, &CAnimBlendAssociationPS::SetDeleteCallback, PATCH_JUMP);
	InjectHook(0x401820, &CAnimBlendAssociationPS::SetFinishCallback, PATCH_JUMP);
	InjectHook(0x401840, &CAnimBlendAssociationPS::dtor2, PATCH_JUMP);
	InjectHook(0x4031F0, &CAnimBlendAssociationPS::UpdateTime, PATCH_JUMP);
	InjectHook(0x4032B0, &CAnimBlendAssociationPS::UpdateBlend, PATCH_JUMP);

	InjectHook(0x401880, &CAnimBlendClumpDataPS::ctor, PATCH_JUMP);
	InjectHook(0x4018B0, &CAnimBlendClumpDataPS::dtor, PATCH_JUMP);
	InjectHook(0x4018F0, &CAnimBlendClumpDataPS::SetNumberOfBones, PATCH_JUMP);
	InjectHook(0x401930, &CAnimBlendClumpDataPS::ForAllFrames, PATCH_JUMP);

	InjectHook(0x4019A0, &CAnimBlendHierarchyPS::Shutdown, PATCH_JUMP);
	InjectHook(0x4019C0, &CAnimBlendHierarchyPS::SetName, PATCH_JUMP);
	InjectHook(0x401AB0, &CAnimBlendHierarchyPS::RemoveAnimSequences, PATCH_JUMP);
	InjectHook(0x4019E0, &CAnimBlendHierarchyPS::CalcTotalTime, PATCH_JUMP);
	InjectHook(0x401A80, &CAnimBlendHierarchyPS::RemoveQuaternionFlips, PATCH_JUMP);
	InjectHook(0x401AD0, &CAnimBlendHierarchyPS::Uncompress, PATCH_JUMP);
	InjectHook(0x401B00, &CAnimBlendHierarchyPS::RemoveUncompressedData, PATCH_JUMP);

	InjectHook(0x401B10, &CAnimBlendNodePS::Init, PATCH_JUMP);
	InjectHook(0x401B30, &CAnimBlendNodePS::Update, PATCH_JUMP);
	InjectHook(0x401DC0, &CAnimBlendNodePS::NextKeyFrame, PATCH_JUMP);
	InjectHook(0x401E70, &CAnimBlendNodePS::CalcDeltas, PATCH_JUMP);
	InjectHook(0x401FE0, &CAnimBlendNodePS::GetCurrentTranslation, PATCH_JUMP);
	InjectHook(0x402110, &CAnimBlendNodePS::GetEndTranslation, PATCH_JUMP);
	InjectHook(0x4021B0, &CAnimBlendNodePS::FindKeyFrame, PATCH_JUMP);

	InjectHook(0x4022D0, &CAnimBlendSequencePS::ctor, PATCH_JUMP);
	InjectHook(0x402300, &CAnimBlendSequencePS::dtor, PATCH_JUMP);
	InjectHook(0x402330, &CAnimBlendSequencePS::SetName, PATCH_JUMP);
	InjectHook(0x402350, &CAnimBlendSequencePS::SetNumFrames, PATCH_JUMP);
	InjectHook(0x4023A0, &CAnimBlendSequencePS::RemoveQuaternionFlips, PATCH_JUMP);
	InjectHook(0x402470, &CAnimBlendSequencePS::dtor2, PATCH_JUMP);

	InjectHook(0x403380, CAnimManagerPS::Initialise, PATCH_JUMP);
	InjectHook(0x4033B0, CAnimManagerPS::Shutdown, PATCH_JUMP);
	InjectHook(0x403410, CAnimManagerPS::UncompressAnimation, PATCH_JUMP);
	InjectHook(0x4034A0, CAnimManagerPS::GetAnimationBlock, PATCH_JUMP);
	InjectHook(0x4034F0, (CAnimBlendHierarchyPS * (*)(const char*, CAnimBlock*))CAnimManagerPS::GetAnimation, PATCH_JUMP);
	InjectHook(0x4035B0, CAnimManagerPS::GetAnimGroupName, PATCH_JUMP);
	InjectHook(0x4035C0, (CAnimBlendAssociationPS*(*)(int, int))&CAnimManagerPS::CreateAnimAssociation, PATCH_JUMP);
	InjectHook(0x4035E0, (CAnimBlendAssociationPS *(*)(int, int))CAnimManagerPS::GetAnimAssociation, PATCH_JUMP);
	InjectHook(0x403600, (CAnimBlendAssociationPS *(*)(int, const char*))CAnimManagerPS::GetAnimAssociation, PATCH_JUMP);
	InjectHook(0x403620, CAnimManagerPS::AddAnimation, PATCH_JUMP);
	InjectHook(0x4036A0, CAnimManagerPS::AddAnimationAndSync, PATCH_JUMP);
	InjectHook(0x403710, CAnimManagerPS::BlendAnimation, PATCH_JUMP);
	InjectHook(0x4038F0, CAnimManagerPS::LoadAnimFiles, PATCH_JUMP);
	InjectHook(0x403A10, (void (*)(const char*))CAnimManagerPS::LoadAnimFile, PATCH_JUMP);
	InjectHook(0x403A40, (void (*)(int, bool))CAnimManagerPS::LoadAnimFile, PATCH_JUMP);
	InjectHook(0x404320, CAnimManagerPS::RemoveLastAnimFile, PATCH_JUMP);

	InjectHook(0x4024B0, RpAnimBlendClumpUpdateAnimationsPS, PATCH_JUMP);
	InjectHook(0x4031B0, (CAnimBlendAssociationPS *(*)(RpClump*))RpAnimBlendClumpGetFirstAssociationPS, PATCH_JUMP);
	InjectHook(0x405240, AnimBlendClumpDestroyPS, PATCH_JUMP);
	InjectHook(0x4052A0, RpAnimBlendAllocateDataPS, PATCH_JUMP);
	InjectHook(0x405430, RpAnimBlendClumpFindFramePS, PATCH_JUMP);
	InjectHook(0x405460, RpAnimBlendClumpFillFrameArrayPS, PATCH_JUMP);
	InjectHook(0x405480, RpAnimBlendClumpInitPS, PATCH_JUMP);
	InjectHook(0x405500, RpAnimBlendClumpIsInitializedPS, PATCH_JUMP);
	InjectHook(0x405520, RpAnimBlendClumpSetBlendDeltasPS, PATCH_JUMP);
	InjectHook(0x405560, RpAnimBlendClumpRemoveAllAssociationsPS, PATCH_JUMP);
	InjectHook(0x405570, RpAnimBlendClumpRemoveAssociationsPS, PATCH_JUMP);
	InjectHook(0x4055C0, RpAnimBlendClumpGetAssociationPS, PATCH_JUMP);
	InjectHook(0x4055F0, RpAnimBlendClumpGetMainAssociationPS, PATCH_JUMP);
	InjectHook(0x405680, RpAnimBlendClumpGetMainPartialAssociationPS, PATCH_JUMP);
	InjectHook(0x4056D0, RpAnimBlendClumpGetMainAssociation_NPS, PATCH_JUMP);
	InjectHook(0x405710, RpAnimBlendClumpGetMainPartialAssociation_NPS, PATCH_JUMP);
	InjectHook(0x405750, (CAnimBlendAssociationPS *(*)(RpClump*, uint))RpAnimBlendClumpGetFirstAssociationPS, PATCH_JUMP);
	InjectHook(0x405780, (CAnimBlendAssociationPS *(*)(CAnimBlendAssociationPS*))RpAnimBlendGetNextAssociationPS, PATCH_JUMP);
	InjectHook(0x4057A0, (CAnimBlendAssociationPS *(*)(CAnimBlendAssociationPS*, uint))RpAnimBlendGetNextAssociationPS, PATCH_JUMP);

	InjectHook(0x4F8920, &CClumpModelInfoPS::CreateInstance, PATCH_JUMP);
	InjectHook(0x4F8830, &CClumpModelInfoPS::SetClump, PATCH_JUMP);
	InjectHook(0x510210, &CPedModelInfoPS::SetClump, PATCH_JUMP);
	
	static auto CEntity__DeleteRwObject_hook = safetyhook::create_mid(0x473FC6, +[](SafetyHookContext& regs)
		{
			RpClump* clump = (RpClump*)regs.eax;
			assert(clump->object.type == rpCLUMP);
			RpClumpForAllAtomics(clump, AtomicRemoveAnimFromSkinCBPS, NULL);
		});
	InjectHook(0x50BAD0, &CModelInfoPS::AddPedModel, PATCH_JUMP);
	Patch(0x5FE004, &CPedModelInfoPS::DeleteRwObject);

	// patch CModelInfo::ShutDown() instead of rewriting that weird code
	//Patch(0x50B3B9+2, &CModelInfoPS::ms_pedModelStore);
	//Patch(0x50B6EC, &CModelInfoPS::ms_pedModelStore);
	//Patch(0x50B6F4, &CModelInfoPS::ms_pedModelStore);
	//Patch(0x50B70B, &CModelInfoPS::ms_pedModelStore);
	//Patch(0x50B708, (BYTE)sizeof(CPedModelInfoPS));

	plugin::Events::initPoolsEvent.after += []()
		{
			CCutsceneObjectPS::objectExt.clear();
			//int32 numObjects = CPools::GetObjectPool()->m_nSize;
			//CCutsceneObjectPS::objectExt.resize(numObjects);
		};

	shutdownModelInfoEvent += []()
		{
			for (int i = 0; i < CModelInfoPS::ms_pedModelStore.numElements; i++)
				CModelInfoPS::ms_pedModelStore.objects[i].Shutdown();
			CModelInfoPS::ms_pedModelStore.numElements = 0;
		};

	plugin::Events::initGameEvent.before += InitialiseGame_hook;

	// bat FX
	extern void CSpecialFX__Update_Patch();
	InjectHook(0x518D9C, CSpecialFX__Update_Patch, PATCH_CALL);
	InjectHook(0x518D9C+5, 0x518DBE, PATCH_JUMP);

#ifdef ADAPTHIERARCHY
	//InjectHook(0x404D3A, cutscene_copyanimation_hook);
	static auto CCutsceneMgr__SetCutsceneAnim_CopyAnimation = safetyhook::create_mid(0x404D34, +[](SafetyHookContext& regs)
		{
			RpClump* clump = (RpClump*)regs.ebx;
			CAnimBlendAssocGroupPS& group = (CAnimBlendAssocGroupPS&)CCutsceneMgr::ms_cutsceneAssociations;
			const char* name = (const char*)(regs.eax);
			regs.eax = (uintptr)group.CopyAnimationForClump(name, clump);
			regs.eip = 0x404D3F;
		});
#endif

	pedikhooks();
	pedhooks();
	objecthooks();
	handhooks();

	// DONE:
	//	-CCutsceneHead::CCutsceneHead
	//	-CCutsceneHead::ProcessControl
	//	-CCutsceneHead::Render
	//	-CCutsceneObject::ProcessControl
	//	-CCutsceneObject::Render
	//	 -CCutsceneObject::RenderLimb
	//	-CCopPed::CopAI
	//	 -CPedModelInfo::CreateHitColModelSkinned
	//	 -CPedModelInfo::AnimatePedColModelSkinned
	//	-CPed::SetModelIndex
	//	-CPed::StartFightDefend
	//	-CPed::FightStrike
	//	-CWorld::ProcessLineOfSightSectorList
	// -CPed::SpawnFlyingComponent	removed
	// TODO:
	// xbox only: script 756
	// hand shit: sub_14C8AA
	// mobile only: CCutsceneHead::RenderLimb ??
}

BOOL WINAPI
DllMain(HINSTANCE hInst, DWORD reason, LPVOID)
{
	if(reason == DLL_PROCESS_ATTACH){
		dllModule = hInst;
/*
		AllocConsole();
		freopen("CONIN$", "r", stdin);
		freopen("CONOUT$", "w", stdout);
		freopen("CONOUT$", "w", stderr);
*/
		GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCSTR)&DllMain, &hDummyHandle);

		if (*(DWORD*)0x5C1E75 == 0xB85548EC)	// 1.0
			patch10();
		else
			return FALSE;
	}

	return TRUE;
}

extern "C" __declspec(dllexport)
uint32_t GetBuildNumber()
{
	return BUILD_ID;
}
