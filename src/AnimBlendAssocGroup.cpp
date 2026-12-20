#include "iii_anim.h"
#include "CAnimBlendAssocGroup.h"

CAnimBlendAssocGroupPS::CAnimBlendAssocGroupPS(void) { ctor(); }
CAnimBlendAssocGroupPS::~CAnimBlendAssocGroupPS(void) { dtor(); }

void
CAnimBlendAssocGroupPS::ctor(void)
{
	assocList = nil;
	numAssociations = 0;
}

void
CAnimBlendAssocGroupPS::dtor(void)
{
	DestroyAssociations();
}

void CAnimBlendAssocGroupPS::DestroyAssociations(void)
{
	if (assocList) {
		//destroy_array(this->assocList, &CAnimBlendAssociation::dtor);
		delete[] assocList;
		assocList = nil;
		numAssociations = 0;
	}
}

void* GetModelFromNameCustom(char* name) {
	char playaName[32];
	if (_strnicmp(name, "player", 6) == 0) {
		CBaseModelInfoPS* pedInfo = (CBaseModelInfoPS*)CModelInfo::GetModelInfo(0);
		strcpy(playaName, pedInfo->GetModelName());
		return GetModelFromName(playaName);
	}

	return GetModelFromName(name);
}

void
CAnimBlendAssocGroupPS::CreateAssociations(const char *name)
{
	int i;
	CAnimBlock *animBlock;

	if(assocList)
		DestroyAssociations();

	animBlock = CAnimManagerPS::GetAnimationBlock(name);
	int numAnims = animBlock->animationCount;
	//void* mem = gta_nw(sizeof(CAnimBlendAssociation) * numAnims + 8);
	//assocList = (CAnimBlendAssociation*)construct_array(
	//	mem, &CAnimBlendAssociation::ctor, &CAnimBlendAssociation::dtor,
	//	sizeof(CAnimBlendAssociation), numAnims);
	assocList = new CAnimBlendAssociationPS[numAnims];

	numAssociations = 0;

	for(i = 0; i < animBlock->animationCount; i++){
		CAnimBlendHierarchyPS *anim = CAnimManagerPS::GetAnimation(animBlock->startAnimation + i);
		CBaseModelInfoPS *model = (CBaseModelInfoPS*)GetModelFromNameCustom(anim->name);
		assert(model);
		printf("Associated anim %s with model %s\n", anim->name, model->GetModelName());
		//RpClump *clump = (RpClump*)model->CreateInstance();
		RpClump* clump = ((RpClump * (__thiscall*)(void*)) (*(void***)model)[3])(model);
#ifdef PED_SKIN
		if(IsClumpSkinned(clump))
			RpClumpForAllAtomics(clump, AtomicRemoveAnimFromSkinCBPS, nil);
#endif
		RpAnimBlendClumpInitPS(clump);
		assocList[i].Init(clump, anim);
		RpClumpDestroy(clump);
		assocList[i].animId = i;
#ifdef VCASSOCGROUP
		const int32 firstAnimId = CAnimManagerPS::ms_aAnimAssocGroupsEx[(uintptr)this].firstAnimId;
		assocList[i].animId = firstAnimId + i;
		//assocList[i].groupId = groupId; // used for replay only
#endif
	}
	numAssociations = animBlock->animationCount;
}

void
CAnimBlendAssocGroupPS::CreateAssociations(const char *blockName, RpClump *clump, const char **animNames, int numAssocs)
{
	int i;
	CAnimBlock* animBlock;

	if(this->assocList)
		DestroyAssociations();

	animBlock = CAnimManagerPS::GetAnimationBlock(blockName);
	//void *mem = gta_nw(sizeof(CAnimBlendAssociation) * numAssocs + 8);
	//this->assocList = (CAnimBlendAssociation *)construct_array(
	//	mem, &CAnimBlendAssociation::ctor, &CAnimBlendAssociation::dtor,
	//	sizeof(CAnimBlendAssociation), numAssocs);
	assocList = new CAnimBlendAssociationPS[numAssocs];

	numAssociations = 0;
	for(i = 0; i < numAssocs; i++){
		assocList[i].Init(clump, CAnimManagerPS::GetAnimation(animNames[i], animBlock));
#ifdef VCASSOCGROUP
		const int32 firstAnimId = CAnimManagerPS::ms_aAnimAssocGroupsEx[(uintptr)this].firstAnimId;
		assocList[i].animId = firstAnimId + i;
#else
		assocList[i].animId = i;
#endif
	}
	numAssociations = numAssocs;
}


CAnimBlendAssociationPS*
CAnimBlendAssocGroupPS::GetAnimation(const char *name)
{
	for(int i = 0; i < this->numAssociations; i++)
		if(gtastrcmp(this->assocList[i].hierarchy->name, name) == 0)
			return &this->assocList[i];
	return NULL;
}

CAnimBlendAssociationPS*
CAnimBlendAssocGroupPS::GetAnimation(uint i)
{
#ifdef VCASSOCGROUP
	auto it = CAnimManagerPS::ms_aAnimAssocGroupsEx.find((uintptr)this);
	const int32 first = it != CAnimManagerPS::ms_aAnimAssocGroupsEx.end() ? it->second.firstAnimId : 0;
	const int32 groupId = it != CAnimManagerPS::ms_aAnimAssocGroupsEx.end() ? it->second.groupId : -1;
	const int32 idx = (int32)i - first;
	if (idx < 0 || idx >= numAssociations) {
		std::string error = std::format("No animation id {} found in anim group {} (valid {}..{}).",
			i, groupId, first, first + numAssociations - 1);
		MessageBox(NULL, error.c_str(), "Error", MB_OK);
		abort();
	}
	return &assocList[idx];
#else
	if (i >= (uint)numAssociations) { /* same message + abort */ }
	return &this->assocList[i];
#endif
}

CAnimBlendAssociationPS*
CAnimBlendAssocGroupPS::CopyAnimation(const char *name)
{
	CAnimBlendAssociationPS *anim = GetAnimation(name);
	if(anim){
		CAnimManagerPS::UncompressAnimation(anim->hierarchy);
		CAnimBlendAssociationPS *copy = (CAnimBlendAssociationPS *)gta_nw(sizeof(CAnimBlendAssociationPS));
		if(copy)
			copy = new (copy) CAnimBlendAssociationPS(*anim);
		return copy;
	}
	return NULL;
}

CAnimBlendAssociationPS*
CAnimBlendAssocGroupPS::CopyAnimation(uint i)
{
	CAnimBlendAssociationPS *anim = GetAnimation(i);
	if(anim){
		CAnimManagerPS::UncompressAnimation(anim->hierarchy);
		CAnimBlendAssociationPS *copy = (CAnimBlendAssociationPS *)gta_nw(sizeof(CAnimBlendAssociationPS));
		if(copy)
			copy = new (copy) CAnimBlendAssociationPS(*anim);
		return copy;
	}
	return NULL;
}

CAnimBlendAssociationPS*
CAnimBlendAssocGroupPS::CopyAnimation(const char *name, RpClump *clump)
{
#ifdef ADAPTHIERARCHY
	CAnimBlendAssociationPS *anim = GetAnimation(name);
	if(anim){
		CAnimManagerPS::UncompressAnimation(anim->hierarchy);
		CAnimBlendAssociationPS *copy = (CAnimBlendAssociationPS *)gta_nw(sizeof(CAnimBlendAssociationPS));
		if(copy)
			copy = new (copy) CAnimBlendAssociationPS(*anim, clump);
		return copy;
	}
	return NULL;
#else
	return CopyAnimation(name);
#endif
}

CAnimBlendAssociationPS*
CAnimBlendAssocGroupPS::CopyAnimation(uint i, RpClump *clump)
{
#ifdef ADAPTHIERARCHY
	CAnimBlendAssociationPS* anim = GetAnimation(i);
	if(anim){
		CAnimManagerPS::UncompressAnimation(anim->hierarchy);
		CAnimBlendAssociationPS *copy = (CAnimBlendAssociationPS *)gta_nw(sizeof(CAnimBlendAssociationPS));
		if(copy)
			copy = new (copy) CAnimBlendAssociationPS(*anim, clump);
		return copy;
	}
	return NULL;
#else
	return CopyAnimation(i);
#endif
}
