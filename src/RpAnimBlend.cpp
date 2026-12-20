#include "iii_anim.h"
#include "NodeName.h"
#include "CVisibilityPlugins.h"


static RpAtomic*
GetAnimHierarchyCallback(RpAtomic *atomic, void *data)
{
	*(RpHAnimHierarchy**)data = RpSkinAtomicGetHAnimHierarchy(atomic);
	return NULL;
}

RpHAnimHierarchy*
GetAnimHierarchyFromSkinClump(RpClump *clump)
{
	RpHAnimHierarchy *hier = NULL;
	RpClumpForAllAtomics(clump, GetAnimHierarchyCallback, &hier);
	return hier;
}

static RwFrame*
GetAnimHierarchyFromClumpCB(RwFrame *frame, void *data)
{
	RpHAnimHierarchy *hier = RpHAnimFrameGetHierarchy(frame);
	if(hier){
		*(RpHAnimHierarchy**)data = hier;
		return NULL;
	}
	RwFrameForAllChildren(frame, GetAnimHierarchyFromClumpCB, data);
	return frame;
}

RpHAnimHierarchy*
GetAnimHierarchyFromClump(RpClump *clump)
{
	RpHAnimHierarchy *retval = NULL;
	RwFrameForAllChildren(RpClumpGetFrame(clump), GetAnimHierarchyFromClumpCB, &retval);
	return retval;
}

void
RpAnimBlendClumpUpdateAnimationsPS(RpClump *clump, float timeDelta)
{
	int i;
	AnimBlendFrameUpdateDataPS updateData;
	float totalLength = 0.0f;
	float totalBlend = 0.0f;
	CAnimBlendLink *link, *next;
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);
	gpAnimBlendClump = (CAnimBlendClumpData*)clumpData;

	if(clumpData->link.next == nil)
		return;

	// Update blend and get node array
	i = 0;
	updateData.foobar = 0;
	for(link = clumpData->link.next; link; link = next){
		next = link->next;
		CAnimBlendAssociationPS *assoc = CAnimBlendAssociationPS::FromLink(link);
		if(assoc->UpdateBlend(timeDelta)){
			if (assoc->hierarchy->sequences) {
				CAnimManagerPS::UncompressAnimation(assoc->hierarchy);
				if (i < 15)
					updateData.nodes[i++] = assoc->GetNode(0);
				if(assoc->flags & ASSOC_MOVEMENT){
					totalLength += assoc->hierarchy->totalLength/assoc->speed * assoc->blendAmount;
					totalBlend += assoc->blendAmount;
				}else{
					updateData.foobar = 1;
				}
			} else {
				printf("anim %s is not loaded\n", assoc->hierarchy->name);
			}
		}
	}
	updateData.nodes[i] = nil;

#ifdef PED_SKIN
	if(IsClumpSkinned(clump))
		clumpData->ForAllFrames(FrameUpdateCallBackSkinnedPS, &updateData);
	else
#endif
		clumpData->ForAllFrames(FrameUpdateCallBackNonSkinnedPS, &updateData);

	for(link = clumpData->link.next; link; link = link->next){
		CAnimBlendAssociationPS *assoc = CAnimBlendAssociationPS::FromLink(link);
		float relSpeed = totalLength == 0.0f ? 1.0f : totalBlend/totalLength;
		assoc->UpdateTime(timeDelta, relSpeed);
	}
	RwFrameUpdateObjects(RpClumpGetFrame(clump));
}

CAnimBlendAssociationPS*
RpAnimBlendClumpGetFirstAssociationPS(RpClump *clump)
{
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);
	if(!RpAnimBlendClumpIsInitializedPS(clump))
		return nil;
	if(clumpData->link.next)
		return CAnimBlendAssociationPS::FromLink(clumpData->link.next);
	return nil;
}

void*
AnimBlendClumpDestroyPS(void* object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
	CAnimBlendClumpDataPS* clumpData = *RPANIMBLENDCLUMPDATA(object);
	if (clumpData) {
		RpAnimBlendClumpRemoveAllAssociationsPS((RpClump*)object);
		clumpData->dtor();
		gtadelete(clumpData);
		*RPANIMBLENDCLUMPDATA(object) = NULL;
	}
	return object;
}

void
RpAnimBlendAllocateDataPS(RpClump *clump)
{
	CAnimBlendClumpDataPS *clumpData = (CAnimBlendClumpDataPS*)gta_nw(sizeof(CAnimBlendClumpDataPS));
	if(clumpData)
		clumpData->ctor();
	*RPANIMBLENDCLUMPDATA(clump) = clumpData;
}

const char*
ConvertBoneTag2BoneName(int tag)
{
	static char *names[] = {
		"Swaist",
		"Supperlegr",
		"Slowerlegr",
		"Sfootr",
		"Supperlegl",
		"Slowerlegl",
		"Sfootl",
		"Smid",
		"Storso",
		"Shead",
		"Supperarmr",
		"Slowerarmr",
		"SRhand",
		"Supperarml",
		"Slowerarml",
		"SLhand",

		// lc01: extra
		"SRhandCh2",
		"SRhandCh2Ch1"
	};
	if(tag <= 15)
		return names[tag];
	if (tag == BONE_SRhandCh2)
		return "SRhandCh2";
	if (tag == BONE_SRhandCh2Ch1)
		return "SRhandCh2Ch1";
	return NULL;
}

BoneTag
ConvertPedNode2BoneTag(int node)
{
	static BoneTag tags[] = { BONE_Swaist,
	                       BONE_Storso,		// this is what Xbox/Mobile use
	                    //  BONE_Smid,		// this is what PS2/PC use
	                      BONE_Shead,
	                      BONE_Supperarml, BONE_Supperarmr,
	                      BONE_SLhand, BONE_SRhand,
	                      BONE_Supperlegl, BONE_Supperlegr,
	                      BONE_Sfootl, BONE_Sfootr,
	                      BONE_Slowerlegr, BONE_Slowerlegl,
				// actual fixed nodes for col hit model so we don't depend on PED_TORSO
	                      BONE_Storso, BONE_Smid };
	if(node > 14)
		return (BoneTag)(-1);
	return tags[node];
}

void
FrameFindByNameCBskin(AnimBlendFrameData *frame, void *arg)
{
	const char *name = ConvertBoneTag2BoneName(frame->m_nNodeId);
	if(name && gtastrcmp(name, (char*)arg) == 0)
		pFrameDataFound = frame;
}

void
FrameFindByBoneCB(AnimBlendFrameData* frame, void* arg)
{
	if (frame->m_nNodeId == (int32)(uintptr)arg)
		pFrameDataFound = frame;
}

AnimBlendFrameData*
RpAnimBlendClumpFindFramePS(RpClump *clump, const char *name)
{
	pFrameDataFound = nil;
#ifdef PED_SKIN
	if(IsClumpSkinned(clump))
		(*RPANIMBLENDCLUMPDATA(clump))->ForAllFrames(FrameFindByNameCBskin, (void*)name);
	else
#endif
		(*RPANIMBLENDCLUMPDATA(clump))->ForAllFrames(FrameFindByNameCBnonskin, (void*)name);
	return pFrameDataFound;
}

AnimBlendFrameData*
RpAnimBlendClumpFindBonePS(RpClump* clump, uint32 boneTag)
{
	pFrameDataFound = nil;
	(*RPANIMBLENDCLUMPDATA(clump))->ForAllFrames(FrameFindByBoneCB, (void*)boneTag);
	return pFrameDataFound;
}

static void
FillFrameArrayCallback(AnimBlendFrameData *frame, void *arg)
{
	AnimBlendFrameData **frames = (AnimBlendFrameData**)arg;
	frames[CVisibilityPlugins::GetFrameHierarchyId(frame->m_pFrame)] = frame;
}

void
RpAnimBlendClumpFillFrameArrayPS(RpClump *clump, AnimBlendFrameData **frames)
{
	CAnimBlendClumpDataPS *clumpData = *RWPLUGINOFFSET(CAnimBlendClumpDataPS*, clump, ClumpOffset);
	if(IsClumpSkinned(clump)){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(clump);
		for(int i = 1; i < 12; i++)
			frames[i] = &clumpData->frames[RpHAnimIDGetIndexPS(hier, ConvertPedNode2BoneTag(i))];
	}else
		clumpData->ForAllFrames(FillFrameArrayCallback, frames);
}

static RwFrame*
FrameForAllChildrenFillFrameArrayCallBack(RwFrame *frame, void *data)
{
	AnimBlendFrameData **frames = (AnimBlendFrameData**)data;
	(*frames)->m_pFrame = frame;
	(*frames)++;
	RwFrameForAllChildren(frame, FrameForAllChildrenFillFrameArrayCallBack, frames);
	return frame;
}

static void
FrameInitCallBack(AnimBlendFrameData *frameData, void*)
{
	frameData->m_nFlags = 0;
	frameData->m_vecResetPos = *RwMatrixGetPos(RwFrameGetMatrix(frameData->m_pFrame));
	frameData->m_nNodeId = -1;
}

void
SkinGetBonePositionsToTable(RpClump *clump, RwV3d *boneTable)
{
	int i, parent;
	RpAtomic *atomic;
	RpSkin *skin;
	RpHAnimHierarchy *hier;
	int numBones;
	RwMatrix m, invmat;
	int stack[32];
	int sp;

	if(boneTable == nil)
		return;

//	atomic = GetFirstAtomic(clump);		// mobile, also VC
	atomic = IsClumpSkinned(clump);		// xbox, seems safer
	assert(atomic);
	skin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(atomic));
	assert(skin);
	hier = GetAnimHierarchyFromSkinClump(clump);
	assert(hier);
	boneTable[0].x = 0.0f;
	boneTable[0].y = 0.0f;
	boneTable[0].z = 0.0f;
	numBones = RpSkinGetNumBonesPS(skin);
	parent = 0;
	sp = 0;
#ifdef FIX_BUGS
	stack[0] = 0;	// i think this is ok
#endif
	for(i = 1; i < numBones; i++){
		RwMatrixCopy(&m, &RpSkinGetSkinToBoneMatricesPS(skin)[i]);
		RwMatrixInvert(&invmat, &m);
		const RwMatrix *x = RpSkinGetSkinToBoneMatricesPS(skin);
		RwV3dTransformPoints(&boneTable[i], &invmat.pos, 1, &x[parent]);
		if(HIERNODEINFO(hier)[i].flags & rpHANIMPUSHPARENTMATRIX)
			stack[++sp] = parent;
		if(HIERNODEINFO(hier)[i].flags & rpHANIMPOPPARENTMATRIX)
			parent = stack[sp--];
		else
			parent = i;

		//assert(parent >= 0 && parent < numBones);
	}
}

void
ZeroFlag(AnimBlendFrameData *frame, void*)
{
	frame->m_nFlags = 0;
}

void
RpAnimBlendClumpInitSkinned(RpClump *clump)
{
	int i;
	RwV3d boneTab[64];
	CAnimBlendClumpDataPS *clumpData;
	RpAtomic *atomic;
	RpSkin *skin;
	RpHAnimHierarchy *hier;
	int numBones;

	RpAnimBlendAllocateDataPS(clump);
	clumpData = *RPANIMBLENDCLUMPDATA(clump);
	atomic = IsClumpSkinned(clump);
	assert(atomic);
	skin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(atomic));
	assert(skin);
	numBones = RpSkinGetNumBonesPS(skin);
	clumpData->SetNumberOfBones(numBones);
	hier = GetAnimHierarchyFromSkinClump(clump);
	assert(hier);
	memset(boneTab, 0, sizeof(boneTab));
	SkinGetBonePositionsToTable(clump, boneTab);

	AnimBlendFrameData *frames = clumpData->frames;
	for(i = 0; i < numBones; i++){
		frames[i].m_nNodeId = HIERNODEID(hier, i);
		frames[i].m_vecResetPos = boneTab[i];
		frames[i].m_pAnimFrame = (RpHAnimStdInterpFrame*)rpHANIMHIERARCHYGETINTERPFRAME(hier, i);
	}
	clumpData->ForAllFrames(ZeroFlag, nil);
	clumpData->frames[0].m_nFlags |= VELOCITY_EXTRACTION;
}

void
RpAnimBlendClumpInitPS(RpClump *clump)
{
	if(IsClumpSkinned(clump)){
		RpAnimBlendClumpInitSkinned(clump);
		return;
	}
	int numFrames = 0;
	CAnimBlendClumpDataPS* clumpData;
	RwFrame* root;
	AnimBlendFrameData* frames;

	RpAnimBlendAllocateDataPS(clump);
	clumpData = *RPANIMBLENDCLUMPDATA(clump);
	root = RpClumpGetFrame(clump);
	RwFrameForAllChildren(root, FrameForAllChildrenCountCBnonskin, &numFrames);
	clumpData->SetNumberOfFrames(numFrames);
	frames = clumpData->frames;
	RwFrameForAllChildren(root, FrameForAllChildrenFillFrameArrayCallBack, &frames);
	clumpData->ForAllFrames(FrameInitCallBack, nil);
	clumpData->frames[0].m_nFlags |= VELOCITY_EXTRACTION;
}

bool
RpAnimBlendClumpIsInitializedPS(RpClump *clump)
{
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);
	return clumpData && clumpData->numFrames != 0;
}

void
RpAnimBlendClumpSetBlendDeltasPS(RpClump *clump, uint mask, float delta)
{
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);
	for(CAnimBlendLink *link = clumpData->link.next; link; link = link->next){
		CAnimBlendAssociationPS *assoc = CAnimBlendAssociationPS::FromLink(link);
		if(mask == 0 || (assoc->flags & mask))
			assoc->blendDelta = delta;
	}
}

void
RpAnimBlendClumpRemoveAllAssociationsPS(RpClump *clump)
{
	RpAnimBlendClumpRemoveAssociationsPS(clump, 0);
}

void
RpAnimBlendClumpRemoveAssociationsPS(RpClump *clump, uint mask)
{
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);
	CAnimBlendLink *next;
	for(CAnimBlendLink *link = clumpData->link.next; link; link = next){
		next = link->next;
		CAnimBlendAssociationPS *assoc = CAnimBlendAssociationPS::FromLink(link);
		if(mask == 0 || (assoc->flags & mask))
			if(assoc)
				(*(void(__thiscall**)(CAnimBlendAssociationPS*, int))assoc->vtable)(assoc, 1);
				//delete assoc;
	}
}

CAnimBlendAssociationPS*
RpAnimBlendClumpGetAssociationPS(RpClump *clump, uint id)
{
	CAnimBlendClumpDataPS* clumpData = *RPANIMBLENDCLUMPDATA(clump);

	if (clumpData == nil) return nil;

	for (CAnimBlendLink* link = clumpData->link.next; link; link = link->next) {
		CAnimBlendAssociationPS* assoc = CAnimBlendAssociationPS::FromLink(link);
		if (assoc->animId == id)
			return assoc;
	}
	return nil;
}

CAnimBlendAssociationPS*
RpAnimBlendClumpGetMainAssociationPS(RpClump *clump, CAnimBlendAssociationPS **assocRet, float *blendRet)
{
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);

	if(clumpData == nil) return nil;

	CAnimBlendAssociationPS *mainAssoc = nil;
	CAnimBlendAssociationPS *secondAssoc = nil;
	float mainBlend = 0.0f;
	float secondBlend = 0.0f;
	for(CAnimBlendLink *link = clumpData->link.next; link; link = link->next){
		CAnimBlendAssociationPS *assoc = CAnimBlendAssociationPS::FromLink(link);

		if(assoc->IsPartial())
			continue;

		if(assoc->blendAmount > mainBlend){
			secondBlend = mainBlend;
			mainBlend = assoc->blendAmount;

			secondAssoc = mainAssoc;
			mainAssoc = assoc;
		}else if(assoc->blendAmount > secondBlend){
			secondBlend = assoc->blendAmount;
			secondAssoc = assoc;
		}
	}
	if(assocRet) *assocRet = secondAssoc;
	if(blendRet) *blendRet = secondBlend;
	return mainAssoc;
}

CAnimBlendAssociationPS*
RpAnimBlendClumpGetMainPartialAssociationPS(RpClump *clump)
{
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);

	if(clumpData == nil) return nil;

	CAnimBlendAssociationPS *mainAssoc = nil;
	float mainBlend = 0.0f;
	for(CAnimBlendLink *link = clumpData->link.next; link; link = link->next){
		CAnimBlendAssociationPS *assoc = CAnimBlendAssociationPS::FromLink(link);

		if(!assoc->IsPartial())
			continue;

		if(assoc->blendAmount > mainBlend){
			mainBlend = assoc->blendAmount;
			mainAssoc = assoc;
		}
	}
	return mainAssoc;
}

CAnimBlendAssociationPS*
RpAnimBlendClumpGetMainAssociation_NPS(RpClump *clump, int n)
{
	int i;
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);

	if(clumpData == nil) return nil;

	i = 0;
	for(CAnimBlendLink *link = clumpData->link.next; link; link = link->next){
		CAnimBlendAssociationPS *assoc = CAnimBlendAssociationPS::FromLink(link);

		if(assoc->IsPartial())
			continue;

		if(i == n)
			return assoc;
		i++;
	}
	return nil;
}

CAnimBlendAssociationPS*
RpAnimBlendClumpGetMainPartialAssociation_NPS(RpClump *clump, int n)
{
	int i;
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);

	if(clumpData == nil) return nil;

	i = 0;
	for(CAnimBlendLink *link = clumpData->link.next; link; link = link->next){
		CAnimBlendAssociationPS *assoc = CAnimBlendAssociationPS::FromLink(link);

		if(!assoc->IsPartial())
			continue;

		if(i == n)
			return assoc;
		i++;
	}
	return nil;
}

CAnimBlendAssociationPS*
RpAnimBlendClumpGetFirstAssociationPS(RpClump *clump, uint mask)
{
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);

	if(clumpData == nil) return nil;

	for(CAnimBlendLink *link = clumpData->link.next; link; link = link->next){
		CAnimBlendAssociationPS *assoc = CAnimBlendAssociationPS::FromLink(link);
		if(assoc->flags & mask)
			return assoc;
	}
	return nil;
}

CAnimBlendAssociationPS*
RpAnimBlendGetNextAssociationPS(CAnimBlendAssociationPS *assoc)
{
	if(assoc->link.next)
		return CAnimBlendAssociationPS::FromLink(assoc->link.next);
	return nil;
}

CAnimBlendAssociationPS*
RpAnimBlendGetNextAssociationPS(CAnimBlendAssociationPS *assoc, uint mask)
{
	CAnimBlendLink *link;
	for(link = assoc->link.next; link; link = link->next){
		assoc = CAnimBlendAssociationPS::FromLink(link);
		if(assoc->flags & mask)
			return assoc;
	}
	return nil;
}

