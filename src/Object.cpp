#include "iii_anim.h"
#include "CPools.h"

RwObject*
GetFirstObjectCallbackPS(RwObject *object, void *data)
{
	*(RwObject**)data = object;
	return NULL;
}

RwObject*
GetFirstObjectPS(RwFrame *frame)
{
	RwObject *object;
	object = NULL;
	RwFrameForAllObjects(frame, GetFirstObjectCallbackPS, &object);
	return object;
}

std::unordered_map<int32, CCutsceneObjectPS::ObjectExt> CCutsceneObjectPS::objectExt = {};

//
// CCutsceneObject
//

WRAPPER void CCutsceneObjectPS::ctor_orig(void) { EAXJMP(0x4BA910); }
WRAPPER void CCutsceneObjectPS::dtor(void) { EAXJMP(0x4BA960); }
WRAPPER void CCutsceneObjectPS::ProcessControl_orig(void) { EAXJMP(0x4BA9C0); }

CCutsceneObjectPS*
CCutsceneObjectPS::ctor(void)
{
	this->ctor_orig();
	ObjectExt *ext = this->getExt();
	ext->renderHead = true;
	ext->renderRightHand = true;
	ext->renderLeftHand = true;
	return this;
}

void
CCutsceneObjectPS::SetModelIndex(uint32 id)
{
	plugin::CallMethod<0x473E70, CEntity*, uint32>(this, id);
	//EntityPS()->SetModelIndex(id);
	assert(RwObjectGetType(m_pRwObject) == rpCLUMP);
	RpAnimBlendClumpInitPS((RpClump*)m_pRwObject);
	(*RPANIMBLENDCLUMPDATA(m_pRwObject))->m_vecVelocity3d = &m_vecMoveSpeed;
	(*RPANIMBLENDCLUMPDATA(m_pRwObject))->frames[0].m_nFlags |= VELOCITY_EXTRACTION_3D;
}

void
CCutsceneObjectPS::ProcessControl(void)
{
	plugin::CallMethod<0x4BA9C0, CCutsceneObject*>((CCutsceneObject*)this);

	//if (GetPosition().x < -2000.0f || GetPosition().x > 2000.0f || GetPosition().y < -2000.0f || GetPosition().y > 2000.0f)
	//{
	//	m_matrix = m_mObjectCoords;
	//}

	if (IsClumpSkinned(GetClump()))
		EntityPS()->UpdateRpHAnim();
}

void
CCutsceneObjectPS::Render(void)
{
	if(IsClumpSkinned(this->GetClump())){
		if(this->GetRenderLeftHand())
			this->RenderLimb(BONE_SLhand);
		if(this->GetRenderRightHand())
			this->RenderLimb(BONE_SRhand);
		if(this->GetRenderHead())
			this->RenderLimb(BONE_Shead);

	}

	//CObject::Render();
	plugin::CallMethod<0x4BB1E0, CObject*>(this);
}

static RpMaterial *MaterialSetAlpha(RpMaterial *material, void *data)
{
	((RwRGBA*)RpMaterialGetColor(material))->alpha = (uint8)(uintptr)data;
	return material;
}

void
CCutsceneObjectPS::PreRender(void)
{
	((void(__thiscall*)(CCutsceneObjectPS*))0x4BAA40)(this);
	
	if ( IsPedModel(m_nModelIndex) )
	{
		RpGeometry* geometry = RpAtomicGetGeometry(GetFirstAtomic(GetClump()));
		RpGeometrySetFlags(geometry, RpGeometryGetFlags(geometry) | rpGEOMETRYMODULATEMATERIALCOLOR);
		RpGeometryForAllMaterials(geometry, MaterialSetAlpha, (void*)255);
	}
}

CCutsceneObjectPS::ObjectExt* CCutsceneObjectPS::getExt(void)
{
	int32 id = CPools::GetObjectRef(this);
	return &objectExt[id];
}

void
CCutsceneObjectPS::RenderLimb(int bone)
{
	RpAtomic *atomic;
	CPedModelInfoPS *mi = (CPedModelInfoPS *)CModelInfo::GetModelInfo(m_nModelIndex);
	switch(bone){
	case BONE_Shead:
		atomic = mi->getHead();
		break;
	case BONE_SLhand:
		atomic = mi->getLeftHand();
		break;
	case BONE_SRhand:
		atomic = mi->getRightHand();
		break;
	default:
		return;
	}
	if(atomic){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(GetClump());
		int idx = RpHAnimIDGetIndexPS(hier, bone);
		RwMatrix *mat = &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx];
		RwFrame *frame = RpAtomicGetFrame(atomic);
		if (!frame)
			return;
		*RwFrameGetMatrix(frame) = *mat;
		RwFrameUpdateObjects(frame);
		RpAtomicRender(atomic);
	}
}

//
// CCutsceneHead
//

CCutsceneHeadPS*
CCutsceneHeadPS::ctor(CObject *object)
{
	RpAtomic *atm;
	((CCutsceneObjectPS*)this)->ctor();
	SetVTable((CPlaceable*)this, (void**)0x5F7C08);
	ObjectExt* ext = this->getExt();

	assert(RwObjectGetType(object->m_pRwObject) == rpCLUMP);
#ifdef PED_SKIN
	//unk1 = 0;
	ext->bIsSkinned = false;
	ext->m_parentObject = (CCutsceneObjectPS*)object;
	// Hide original head
	if(IsClumpSkinned(object->m_pRwClump)){
		ext->m_parentObject->SetRenderHead(false);
		ext->bIsSkinned = true;
	}else
#endif
	{
		m_pHeadNode = RpAnimBlendClumpFindFrame((RpClump*)object->m_pRwObject, "Shead")->m_pFrame;
		atm = (RpAtomic*)GetFirstObject(m_pHeadNode);
		if(atm){
			assert(RwObjectGetType((RwObject*)atm) == rpATOMIC);
			RpAtomicSetFlags(atm, RpAtomicGetFlags(atm) & ~rpATOMICRENDER);
		}
	}

	return this;
}

void
CCutsceneHeadPS::ProcessControl(void)
{
	RpAtomic *atm;
	RpHAnimHierarchy *hier;

	// android/xbox calls is at the end
	//CPhysical::ProcessControl();
	//plugin::CallMethod<0x495F10, CPhysical*>(this);

	ObjectExt *ext = this->getExt();
#ifdef PED_SKIN
	if(ext->bIsSkinned){
		EntityPS()->UpdateRpHAnim();
		UpdateRwFrame();

		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ext->m_parentObject->GetClump());
		int idx = RpHAnimIDGetIndexPS(hier, BONE_Shead);
		RwMatrix *mat = &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx];
		if(RwV3dLength(&mat->pos) > 100.0f){
			m_matrix.SetRotateY(PI/2);
			m_matrix = CMatrix(mat, false) * m_matrix;
		}
	}else
#endif
	{
		m_matrix.SetRotateY(PI/2);
		m_matrix = CMatrix(RwFrameGetLTM(m_pHeadNode), false) * m_matrix;
	}

	assert(RwObjectGetType(m_pRwObject) == rpCLUMP);
	atm = GetFirstAtomic((RpClump*)m_pRwObject);
	hier = RpSkinAtomicGetHAnimHierarchy(atm);
	RpHAnimHierarchyAddAnimTime(hier, CTimer::ms_fTimeStepNonClipped / 50.0f);

	plugin::CallMethod<0x495F10, CPhysical*>(this);
}

void
CCutsceneHeadPS::Render(void)
{
	RpAtomic *atm;

	ObjectExt *ext = this->getExt();
#ifdef PED_SKIN
	if(ext->bIsSkinned){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ext->m_parentObject->GetClump());
		RpHAnimHierarchyUpdateMatrices(hier);
		int idx = RpHAnimIDGetIndexPS(hier, BONE_Shead);
		RwMatrix *mat = &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx];
		if(RwV3dLength(&mat->pos) > 100.0f){
			m_matrix.SetRotateY(PI/2);
			m_matrix = CMatrix(mat, false) * m_matrix;
		}
		// This is head...it has no limbs
#ifndef FIX_BUGS
		RenderLimb(BONE_SLhand);
		RenderLimb(BONE_SRhand);
#endif
	}else
#endif
	{
		m_matrix.SetRotateY(PI/2);
		m_matrix = CMatrix(RwFrameGetLTM(m_pHeadNode), false) * m_matrix;
	}

	UpdateRwFrame();

	assert(RwObjectGetType(m_pRwObject) == rpCLUMP);
	atm = GetFirstAtomic((RpClump*)m_pRwObject);
	RpHAnimHierarchyUpdateMatrices(RpSkinAtomicGetHAnimHierarchy(atm));

	//CObject::Render();
	plugin::CallMethod<0x4BB1E0, CObject*>(this);
}

void
objecthooks(void)
{
	InjectHook(0x404CA6, &CCutsceneObjectPS::ctor);
	InjectHook(0x4BA5EC, &CCutsceneObjectPS::ctor);
	InjectHook(0x4BA980, &CCutsceneObjectPS::SetModelIndex, PATCH_JUMP);

	Patch(0x5F7CA0, &CCutsceneObjectPS::ProcessControl);
	Patch(0x5F7CB0, &CCutsceneObjectPS::PreRender);
	Patch(0x5F7CB4, &CCutsceneObjectPS::Render);


	InjectHook(0x404CE8, &CCutsceneHeadPS::ctor);
	Patch(0x5F7C28, &CCutsceneHeadPS::ProcessControl);
	Patch(0x5F7C3C, &CCutsceneHeadPS::Render);
}
