#include "iii_anim.h"
#include "CVisibilityPlugins.h"
#include "NodeName.h"
#include "CSurfaceTable.h"

WRAPPER void CClumpModelInfoPS::SetFrameIds(RwObjectNameIdAssocation *ids) { EAXJMP(0x4F8BB0); }
WRAPPER void __fastcall CPedModelInfo__DeleteRwObject_orig(CPedModelInfoPS*) { EAXJMP(0x510280); }

WRAPPER RpAtomic *CClumpModelInfoPS::SetAtomicRendererCB(RpAtomic*, void*) { EAXJMP(0x4F8940); }
WRAPPER RwFrame *CClumpModelInfoPS::FindFrameFromNameCB(RwFrame *frame, void *data) { EAXJMP(0x4F8960); }
WRAPPER RwFrame *CClumpModelInfoPS::FindFrameFromIdCB(RwFrame *frame, void *data) { EAXJMP(0x4F8AD0); }

// Render a ped with clump alpha
RpAtomic*
CVisibilityPlugins__RenderPedCB(RpAtomic *atomic)
{
	//int alpha = CVisibilityPlugins::GetClumpAlpha(RpAtomicGetClump(atomic));
	//if(alpha == 255)
	//	AtomicDefaultRenderCallBack(atomic);
	//else
	//	CVisibilityPlugins::RenderAlphaAtomic(atomic, alpha);
	//return atomic;

	int32 alpha;
	RwV3d cam2atm;

	RwV3dSub(&cam2atm, &RwFrameGetLTM(RpAtomicGetFrame(atomic))->pos, CVisibilityPlugins::ms_pCameraPosn);
	if (RwV3dDotProduct(&cam2atm, &cam2atm) < CVisibilityPlugins::ms_pedLod1Dist) {
		alpha = CVisibilityPlugins::GetClumpAlpha(RpAtomicGetClump(atomic));
		if (alpha == 255)
			AtomicDefaultRenderCallBack(atomic);
		else
			CVisibilityPlugins::RenderAlphaAtomic(atomic, alpha);
	}
	return atomic;
}

static RpAtomic*
SetHierarchyForSkinAtomic(RpAtomic *atomic, void *data)
{
	RpSkinAtomicSetHAnimHierarchy(atomic, (RpHAnimHierarchy*)data);
	return NULL;
}

RpHAnimAnimation*
HAnimAnimationCreateForHierarchy(RpHAnimHierarchy *hier)
{
	int i;
#if defined FIX_BUGS || defined LIBRW
	int numNodes = hier->numNodes*2;	// you're supposed to have at least two KFs per node
#else
	int numNodes = hier->numNodes;
#endif
	RpHAnimAnimation *anim = RpHAnimAnimationCreate(rpHANIMSTDKEYFRAMETYPEID, numNodes, 0, 0.0f);
	if(anim == nil)
		return nil;
	RpHAnimStdKeyFrame *frame;
	for(i = 0; i < numNodes; i++){
		frame = (RpHAnimStdKeyFrame*)HANIMFRAME(anim, i);	// games uses struct size here, not safe
		frame->q.real = 1.0f;
		frame->q.imag.x = frame->q.imag.y = frame->q.imag.z = 0.0f;
		frame->t.x = frame->t.y = frame->t.z = 0.0f;
#if defined FIX_BUGS || defined LIBRW
		// times are subtracted and divided giving NaNs
		// so they can't both be 0
		frame->time = i/hier->numNodes;
#else
		frame->time = 0.0f;
#endif
		frame->prevFrame = nil;
	}
	return anim;
}

RpClump*
CClumpModelInfoPS::CreateInstance(void)
{
//	RpClump *clump = this->clump;
//	if(clump == NULL)
//		return NULL;
//
////	RpClump *clone, *clone2;
////	clone2 = RpClumpClone(clump);
////	clone = RpClumpClone(clone2);	// to reverse order of frames again...
////	RpClumpDestroy(clone2);
////	//clone = clone2;
//
//	RpClump *clone = RpClumpClone(clump);
//	assert(clone);
//	if(IsClumpSkinned(clone)){
//		RpHAnimHierarchy *hier = GetAnimHierarchyFromClump(clone);
//		assert(clone->object.type == rpCLUMP);
//		RpClumpForAllAtomics(clone, SetHierarchyForSkinAtomic, hier);
//		RpHAnimAnimation *anim = HAnimAnimationCreateForHierarchy(hier);
//		RpHAnimHierarchySetCurrentAnim(hier, anim);
//		RpHAnimHierarchySetFlags(hier, rpHANIMHIERARCHYUPDATEMODELLINGMATRICES|rpHANIMHIERARCHYUPDATELTMS);
//		// xbox nonsense:
//		// v6 = RpSkinGeometryGetSkin(v5->geometry);
//		// RpSkinGetNumBonesPS(v6);
//		RpHAnimHierarchyUpdateMatrices(hier);
//	}
//	return clone;

	if (clump == nil)
		return nil;
	RpClump* clone = RpClumpClone(clump);
	//RpClump *clone, *clone2;
	//clone2 = RpClumpClone(clump);
	//clone = RpClumpClone(clone2);	// to reverse order of frames again...
	//RpClumpDestroy(clone2);
	//clone = clone2;

#ifdef PED_SKIN
	if (IsClumpSkinned(clone)) {
		RpHAnimHierarchy* hier;
		RpHAnimAnimation* anim;

		hier = GetAnimHierarchyFromClump(clone);
		assert(hier);
		// This seems dangerous as only the first atomic will get a hierarchy
		// can we guarantee this if hands and head are also in the clump?
		RpClumpForAllAtomics(clone, SetHierarchyForSkinAtomic, hier);
		anim = HAnimAnimationCreateForHierarchy(hier);
		assert(anim && anim->interpInfo && anim->pFrames);
		RpHAnimHierarchySetCurrentAnim(hier, anim);
		RpHAnimHierarchySetFlags(hier, (RpHAnimHierarchyFlag)(rpHANIMHIERARCHYUPDATEMODELLINGMATRICES | rpHANIMHIERARCHYUPDATELTMS));
		// the rest is xbox only:
		// RpSkinGetNumBonesPS(RpSkinGeometryGetSkin(RpAtomicGetGeometry(IsClumpSkinned(clone))));
		RpHAnimHierarchyUpdateMatrices(hier);
	}
#endif
	return clone;
}

void
CClumpModelInfoPS::SetClump(RpClump *clump)
{
	assert(clump->object.type == rpCLUMP);
	this->clump = clump;
	CVisibilityPlugins::SetClumpModelInfo(this->clump, (CClumpModelInfo*)this);
	AddTexDictionaryRef();
	RpClumpForAllAtomics(clump, SetAtomicRendererCB, nil);

#ifdef PED_SKIN
	if(IsClumpSkinned(clump)){
		int i;
		RpHAnimHierarchy *hier;
		RpAtomic *skinAtomic;
		RpSkin *skin;

		// mobile:
//		hier = nil;
//		RwFrameForAllChildren(RpClumpGetFrame(clump), GetHierarchyFromChildNodesCB, &hier);
//		assert(hier);
//		RpClumpForAllAtomics(clump, SetHierarchyForSkinAtomic, hier);
//		skinAtomic = GetFirstAtomic(clump);

		// xbox:
		hier = GetAnimHierarchyFromClump(clump);
		assert(hier);
		RpSkinAtomicSetHAnimHierarchy(IsClumpSkinned(clump), hier);
		skinAtomic = IsClumpSkinned(clump);

		assert(skinAtomic);
		skin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(skinAtomic));
		// ignore const
		for(i = 0; i < RpGeometryGetNumVertices(RpAtomicGetGeometry(skinAtomic)); i++){
			RwMatrixWeights *weights = (RwMatrixWeights*)&RpSkinGetVertexBoneWeightsPS(skin)[i];
			float sum = weights->w0 + weights->w1 + weights->w2 + weights->w3;
			weights->w0 /= sum;
			weights->w1 /= sum;
			weights->w2 /= sum;
			weights->w3 /= sum;
		}
		RpHAnimHierarchySetFlags(hier, (RpHAnimHierarchyFlag)(rpHANIMHIERARCHYUPDATEMODELLINGMATRICES|rpHANIMHIERARCHYUPDATELTMS));
	}
	if(!bLC01 && strcmp(GetModelName(), "playerh") == 0){
		// playerh is incompatible with the xbox player skin
		// so check if player model is skinned and only apply skin to head if it isn't
		CPedModelInfo *body = (CPedModelInfo*)CModelInfo::GetModelInfo(MODEL_PLAYER);
		if(!(body->m_pClump && IsClumpSkinned(body->m_pClump)))
			RpClumpForAllAtomics(clump, SetAtomicRendererCB, (void*)CVisibilityPlugins::RenderPlayerCB);
	}
#else
	if(strcmp(GetModelName(), "playerh") == 0)
		RpClumpForAllAtomics(clump, SetAtomicRendererCB, (void*)CVisibilityPlugins::RenderPlayerCB);
#endif
}


struct LimbCBarg {
	CPedModelInfoPS *pedmodelinfo;
	RpClump *clump;
	RpAtomic *atomics[3];
};

RpAtomic*
CPedModelInfo__findLimbsCb(RpAtomic *atomic, void *data)
{
	LimbCBarg *limbs = (LimbCBarg*)data;
	RwFrame *frame = RpAtomicGetFrame(atomic);
	const char *name = GetFrameNodeName(frame);
	if(lcstrcmp(name, "Shead01") == 0){
		limbs->atomics[0] = atomic;
		limbs->pedmodelinfo->m_head = atomic;
	}else if(lcstrcmp(name, "SLhand01") == 0){
		limbs->atomics[1] = atomic;
		limbs->pedmodelinfo->m_lhand = atomic;
	}else if(lcstrcmp(name, "SRhand01") == 0){
		limbs->atomics[2] = atomic;
		limbs->pedmodelinfo->m_rhand = atomic;
	}else
		return atomic;
	AttachRimPipeToRwObject((RwObject*)atomic);
	RpClumpRemoveAtomic(limbs->clump, atomic);
	RwFrameRemoveChild(frame);
	return atomic;
}

// Only used with unskinned geometry
RwObjectNameIdAssocation CPedModelInfoPS::m_pPedIds[12] = {
	{ "Smid",	PED_TORSO, 0, },	// that is strange...
	{ "Shead",	PED_HEAD, 0, },
	{ "Supperarml",	PED_UPPERARML, 0, },
	{ "Supperarmr",	PED_UPPERARMR, 0, },
	{ "SLhand",	PED_HANDL, 0, },
	{ "SRhand",	PED_HANDR, 0, },
	{ "Supperlegl",	PED_UPPERLEGL, 0, },
	{ "Supperlegr",	PED_UPPERLEGR, 0, },
	{ "Sfootl",	PED_FOOTL, 0, },
	{ "Sfootr",	PED_FOOTR, 0, },
	{ "Slowerlegr",	PED_LOWERLEGR, 0, },
	{ NULL,	0, 0, },
};

void
CPedModelInfoPS::SetClump(RpClump *clump)
{
#ifdef PED_SKIN
	// CB has to be set here before atomics are detached from clump
	if(strcmp(GetModelName(), "player") == 0)
		RpClumpForAllAtomics(clump, SetAtomicRendererCB, (void*)CVisibilityPlugins::RenderPlayerCB);
	if(IsClumpSkinned(clump)){
		LimbCBarg limbs = { this, clump, { 0, 0, 0 } };
		RpClumpForAllAtomics(clump, CPedModelInfo__findLimbsCb, &limbs);
	}
	CClumpModelInfoPS::SetClump(clump);
	SetFrameIds(m_pPedIds);
	if(m_hitColModel == nil && !IsClumpSkinned(clump))
		CreateHitColModel();
	// And again because CClumpModelInfo resets it
	if(strcmp(GetModelName(), "player") == 0)
		RpClumpForAllAtomics(this->clump, SetAtomicRendererCB, (void*)CVisibilityPlugins::RenderPlayerCB);
	else if(IsClumpSkinned(clump))
		// skinned peds have no low detail version, so they don't have the right render Cb
		RpClumpForAllAtomics(this->clump, SetAtomicRendererCB, (void*)CVisibilityPlugins__RenderPedCB);
#else
	CClumpModelInfo::SetClump(clump);
	SetFrameIds(m_pPedIds);
	if(m_hitColModel == nil)
		CreateHitColModel();
	if(strcmp(GetModelName(), "player") == 0)
		RpClumpForAllAtomics(m_clump, SetAtomicRendererCB, (void*)CVisibilityPlugins::RenderPlayerCB);
#endif
}

CPedModelInfoPS::CPedModelInfoPS(void)
{
	((void(__thiscall*)(CPedModelInfoPS*))0x50BFA0)(this);
	this->m_head = this->m_lhand = this->m_rhand = NULL;
}

CStore_PedModelInfo CModelInfoPS::ms_pedModelStore = { 0 };
uint8 GetMaxPedModels() { return injector::ReadMemory<uint8>(0x50BAD0 + 6); }

CPedModelInfoPS*
CModelInfoPS::AddPedModel(int id)
{
	if (CModelInfoPS::ms_pedModelStore.numElements == 0) {
		CModelInfoPS::ms_pedModelStore.objects.resize(GetMaxPedModels());
	}

	if(CModelInfoPS::ms_pedModelStore.numElements >= GetMaxPedModels())
		printf("Size of this thing:%d needs increasing\n", GetMaxPedModels());
	CPedModelInfoPS *modelInfo;
	modelInfo = &CModelInfoPS::ms_pedModelStore.objects[CModelInfoPS::ms_pedModelStore.numElements++];
	modelInfo->clump = NULL;
	CBaseModelInfo** modelInfoPtrs = injector::ReadMemory<CBaseModelInfo**>(0x4010E0 + 3, false);
	modelInfoPtrs[id] = modelInfo;
	return modelInfo;
}

void
CPedModelInfoPS::DeleteRwObject(void)
{
	RwFrame *frame;
#define DESTROY(a) \
	if(this->a){\
		frame = RpAtomicGetFrame(this->a);\
		RpAtomicDestroy(this->a);\
		RwFrameDestroy(frame);\
		this->a = NULL;\
	}
	DESTROY(m_head)
	DESTROY(m_lhand)
	DESTROY(m_rhand)
#undef	DESTROY

	CPedModelInfo__DeleteRwObject_orig(this);
}

struct ColModelNodeInfo
{
	char *name;
	int pednode;
	int piecetype;
	float x;
	float z;
	float radius;
};


/*
// Names and tags mixed because there is no tag for everything
ColLimb m_pColNodeInfos[8] = {
	{ NULL,         PED_HEAD,        6,  0.0f,   0.05f, 0.2f },
	{ "Storso",     0,               0,  0.0f,   0.15f, 0.2f },
	{ "Storso",     0,               0,  0.0f,  -0.05f, 0.3f },
	{ NULL,         PED_TORSO,       1,  0.0f,  -0.07f, 0.3f },
	{ NULL,         PED_UPPERARML,   2,  0.07f, -0.1f,  0.2f },
	{ NULL,         PED_UPPERARMR,   3, -0.07f, -0.1f,  0.2f },
	{ "Slowerlegl", 0,               4,  0.0f,   0.07f, 0.25f },
	{ NULL,         PED_LOWERLEGR,   5,  0.0f,   0.07f, 0.25f },
};
*/
// We can't use strings for skinned animations but we want all bone
// tags, so do a little hack with PED_TORSO2 and PED_LOWERLEGL
#define NUMPEDINFONODES 10
ColModelNodeInfo m_pColNodeInfos[NUMPEDINFONODES] = {
	{ NULL,         PED_HEAD,          6,  0.0f,   0.05f, 0.2f },
	{ "Storso",     PED_ACTUAL_TORSO,  0,  0.0f,   0.15f, 0.2f },	// Storso
	{ "Storso",     PED_ACTUAL_TORSO,  0,  0.0f,  -0.05f, 0.3f },	// Storso
	{ "Smid",       PED_ACTUAL_MID,    1,  0.0f,  -0.07f, 0.3f },	// Smid
	{ NULL,         PED_UPPERARML,     2,  0.07f, -0.1f,  0.2f },
	{ NULL,         PED_UPPERARMR,     3, -0.07f, -0.1f,  0.2f },
	{ "Slowerlegl", PED_LOWERLEGL,     4,  0.0f,   0.07f, 0.25f },
	{ NULL,         PED_LOWERLEGR,     5,  0.0f,   0.07f, 0.25f },
	// Add the feet from VC
	{ NULL,		PED_FOOTL,         4,  0.0f,   0.0f, 0.15f },
	{ NULL,		PED_FOOTR,         5,  0.0f,   0.0f, 0.15f },
};

//// VC, but doesn't work a lot better either
//#define NUMPEDINFONODES 10
//ColModelNodeInfo m_pColNodeInfos[NUMPEDINFONODES] = {
//	{ NULL,		PED_HEAD,       6,  0.0f,   0.05f, 0.15f },
//	{ "Storso",	PED_TORSO,      0,  0.0f,   0.15f, 0.2f },
//	{ "Storso",	PED_TORSO,      0,  0.0f,  -0.05f, 0.25f },
//	{ NULL,		PED_TORSO,      1,  0.0f,  -0.25f, 0.25f },
//	{ NULL,		PED_UPPERARML,  2,  0.03f, -0.05f, 0.16f },
//	{ NULL,		PED_UPPERARMR,  3, -0.03f, -0.05f,  0.16f },
//	{ "Slowerlegl",	PED_LOWERLEGL,  4,  0.0f,   0.15f, 0.2f },
//	{ NULL,		PED_LOWERLEGR,  5,  0.0f,   0.15f, 0.2f },
//	{ NULL,		PED_FOOTL,      4,  0.0f,   0.15f, 0.15f },
//	{ NULL,		PED_FOOTR,      5,  0.0f,   0.15f, 0.15f },
//};


CColModel*
CPedModelInfoPS::AnimatePedColModelSkinned(RpClump *clump)
{
	CColModel *colmodel = this->m_hitColModel;
	if(colmodel == NULL){
		this->CreateHitColModelSkinned(clump);
#ifndef FIX_BUGS
		return this->m_hitColModel;
#endif
	}
	RwMatrix *invmat, *mat;
	CColSphere *spheres = colmodel->m_pSpheres;
	RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(clump);
	invmat = RwMatrixCreate();
	mat = RwMatrixCreate();
	RwMatrixInvert(invmat, &RpClumpGetFrame(clump)->modelling);
	for(int i = 0; i < NUMPEDINFONODES; i++){
		RwV3d pos;
		pos.x = pos.y = pos.z = 0.0f;
		*mat = *invmat;
		int id = ConvertPedNode2BoneTag(m_pColNodeInfos[i].pednode);
		int idx = RpHAnimIDGetIndexPS(hier, id);
		RwMatrixTransform(mat, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx], rwCOMBINEPRECONCAT);
		RwV3dTransformPoints(&pos, &pos, 1, mat);
		spheres[i].m_vecCenter.x = pos.x + m_pColNodeInfos[i].x;
		spheres[i].m_vecCenter.y = pos.y + 0.0f;
		spheres[i].m_vecCenter.z = pos.z + m_pColNodeInfos[i].z;
	}
	RwMatrixDestroy(invmat);
	RwMatrixDestroy(mat);
	return colmodel;
}

CColModel*
CPedModelInfoPS::AnimatePedColModel(CColModel *colmodel, RwFrame *frame)
{
	RwObjectAssociation nameAssoc;
	RwObjectAssociation idAssoc;
	RwMatrix* mat = RwMatrixCreate();
	CColSphere* spheres = colmodel->m_pSpheres;

	for (int i = 0; i < NUMPEDINFONODES; i++) {
		RwFrame* f = nil;
		if (m_pColNodeInfos[i].name) {
			nameAssoc.name = m_pColNodeInfos[i].name;
			nameAssoc.out = nil;
			RwFrameForAllChildren(frame, FindFrameFromNameCB, &nameAssoc);
			f = nameAssoc.out;
		}
		else {
			idAssoc.id = m_pColNodeInfos[i].pednode;
			idAssoc.out = nil;
			RwFrameForAllChildren(frame, FindFrameFromIdCB, &idAssoc);
			f = idAssoc.out;
		}
		if (f) {
			RwMatrixCopy(mat, RwFrameGetMatrix(f));

			for (f = RwFrameGetParent(f); f; f = RwFrameGetParent(f)) {
				RwMatrixTransform(mat, RwFrameGetMatrix(f), rwCOMBINEPOSTCONCAT);
				if (RwFrameGetParent(f) == frame)
					break;
			}

			spheres[i].m_vecCenter = mat->pos + CVector(m_pColNodeInfos[i].x, 0.0f, m_pColNodeInfos[i].z);
		}
	}

	return colmodel;
}

CColModel*
CPedModelInfoPS::AnimatePedColModelWorld(CColModel *colmodel, RwFrame *frame)
{
	RwObjectAssociation search;
	RwMatrix *mat = RwMatrixCreate();
	CColSphere *spheres = colmodel->m_pSpheres;
	
	for(int i = 0; i < NUMPEDINFONODES; i++){
		if(m_pColNodeInfos[i].name){
			search.name = m_pColNodeInfos[i].name;
			search.out = NULL;
			RwFrameForAllChildren(frame, FindFrameFromNameCB, &search);
		}else{
			search.id = m_pColNodeInfos[i].pednode;
			search.out = NULL;
			RwFrameForAllChildren(frame, FindFrameFromIdCB, &search);
		}
		
		RwFrame *f = search.out;
		if(f){
			RwMatrixCopy(mat, RwFrameGetMatrix(f));
			
			RwV3d point = {0.0f, 0.0f, 0.0f};
			RwV3dTransformPoints(&point, &point, 1, mat);
			
			spheres[i].m_vecCenter.x = point.x + m_pColNodeInfos[i].x;
			spheres[i].m_vecCenter.y = point.y + 0.0f;
			spheres[i].m_vecCenter.z = point.z + m_pColNodeInfos[i].z;
		}
	}
	
	return colmodel;
}

CColModel*
CPedModelInfoPS::AnimatePedColModelSkinnedWorld(RpClump *clump)
{
	CColModel *colmodel = this->m_hitColModel;
	if(colmodel == NULL)
		this->CreateHitColModelSkinned(clump);
	
	CColSphere *spheres = colmodel->m_pSpheres;
	RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(clump);
	
	for(int i = 0; i < NUMPEDINFONODES; i++)
	{	
		RwV3d point = {0.0f, 0.0f, 0.0f};
		BoneTag id = ConvertPedNode2BoneTag(m_pColNodeInfos[i].pednode);
		int idx = RpHAnimIDGetIndexPS(hier, id);
		
		RwV3dTransformPoints(&point, &point, 1, &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx]);
		
		spheres[i].m_vecCenter.x = point.x + m_pColNodeInfos[i].x;
		spheres[i].m_vecCenter.y = point.y + 0.0f;
		spheres[i].m_vecCenter.z = point.z + m_pColNodeInfos[i].z;
	}
	
	return colmodel;
}

CColModel* CPedModelInfoPS::CreateColModel(void)
{
	CColModel* colmodel = (CColModel*)gta_nw(sizeof(CColModel));
	plugin::CallMethod<0x411680, CColModel*>(colmodel);
	return colmodel;
}

void
CPedModelInfoPS::CreateHitColModelSkinned(RpClump *clump)
{
	CColModel* colmodel = CreateColModel();
	CColSphere* spheres = (CColSphere*)RwMalloc(NUMPEDINFONODES * sizeof(CColSphere));

	for (int i = 0; i < NUMPEDINFONODES; i++) {
		spheres[i].m_vecCenter.x = 0.0f;
		spheres[i].m_vecCenter.y = 0.0f;
		spheres[i].m_vecCenter.z = 0.0f;
		spheres[i].m_fRadius = m_pColNodeInfos[i].radius;
		spheres[i].m_surface.material = SURFACE_PED;
		spheres[i].m_surface.flag = m_pColNodeInfos[i].piecetype;
	}
	colmodel->m_pSpheres = spheres;
	colmodel->m_nNumOfSpheres = NUMPEDINFONODES;
	colmodel->m_boundSphere.Set(2.0f, CVector(0.0f, 0.0f, 0.0f), 0, 0);
	colmodel->m_boundBox.Set(CVector(-0.5f, -0.5f, -1.2f), CVector(0.5f, 0.5f, 1.2f), 0, 0);
	colmodel->m_nColLevel = GENERIC;
	m_hitColModel = colmodel;
}

void
CPedModelInfoPS::CreateHitColModel(void)
{
	RwObjectAssociation search;
	CVector center;
	//CColModel *colmodel = (CColModel*)gta_nw(sizeof(CColModel));
	//colmodel->ctor();
	CColModel* colmodel = CreateColModel();
	CColSphere *spheres = (CColSphere*)RwMalloc(NUMPEDINFONODES*sizeof(CColSphere));
	RwFrame *root = RpClumpGetFrame(this->clump);
	RwMatrix *mat = RwMatrixCreate();
	for(int i = 0; i < NUMPEDINFONODES; i++){
		if(m_pColNodeInfos[i].name){
			search.name = m_pColNodeInfos[i].name;
			search.out = NULL;
			RwFrameForAllChildren(root, FindFrameFromNameCB, &search);
		}else{
			search.id = m_pColNodeInfos[i].pednode;
			search.out = NULL;
			RwFrameForAllChildren(root, FindFrameFromIdCB, &search);
		}
		RwFrame *f = search.out;
		if(f){
			float radius = m_pColNodeInfos[i].radius;
			if(m_pColNodeInfos[i].piecetype == 6)
				RwFrameForAllObjects(f, (RwObjectCallBack)0x5104A0, &radius);	// FindHeadRadiusCB
			RwMatrixTransform(mat, &f->modelling, rwCOMBINEREPLACE);
			const char *name = GetFrameNodeName(f);
			for(f = RwFrameGetParent(f); f; f = RwFrameGetParent(f)){
				name = GetFrameNodeName(f);
				RwMatrixTransform(mat, &f->modelling, rwCOMBINEPOSTCONCAT);
				if(RwFrameGetParent(f) == root)
					break;
			}
			center.x = mat->pos.x + m_pColNodeInfos[i].x;
			center.y = mat->pos.y + 0.0f;
			center.z = mat->pos.z + m_pColNodeInfos[i].z;
			spheres[i].Set(radius, center, 17, m_pColNodeInfos[i].piecetype);
		}else
			assert(0);
	}
	RwMatrixDestroy(mat);
	colmodel->m_pSpheres = spheres;
	colmodel->m_nNumOfSpheres = NUMPEDINFONODES;
	colmodel->m_boundSphere.Set(2.0f, CVector(0.0f, 0.0f, 0.0f), SURFACE_DEFAULT, 0);
	colmodel->m_boundBox.Set(CVector(-0.5f, -0.5f, -1.2f), CVector(0.5f, 0.5f, 1.2f), SURFACE_DEFAULT, 0);
	colmodel->m_nColLevel = GENERIC;
	m_hitColModel = colmodel;
}
