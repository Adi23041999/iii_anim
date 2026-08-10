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

#include "CWorld.h"
#include "CGame.h"
class CPtrNodeTEST
{
public:
	void *item;
	CPtrNodeTEST *prev;
	CPtrNodeTEST *next;

	void*
		CPtrNodeTEST::operator new(size_t) {
		CPtrNodeTEST* node = (CPtrNodeTEST*)CPools::ms_pPtrNodePool->New();
		assert(node);
		return node;
	}

	void
		CPtrNodeTEST::operator delete(void* p, size_t) {
		CPools::ms_pPtrNodePool->Delete((CPtrNode*)p);
	}
};

class CPtrListTEST
{
public:
	CPtrNodeTEST *first;

	CPtrListTEST(void) { first = nil; }
	~CPtrListTEST(void) { Flush(); }
	CPtrNodeTEST *FindItem(void *item){
		CPtrNodeTEST *node;
		for(node = first; node; node = node->next)
			if(node->item == item)
				return node;
		return nil;
	}
	CPtrNodeTEST *InsertNode(CPtrNodeTEST *node){
		node->prev = nil;
		node->next = first;
		if(first)
			first->prev = node;
		first = node;
		return node;
	}
	CPtrNodeTEST *InsertItem(void *item){
		CPtrNodeTEST *node = new CPtrNodeTEST;
		node->item = item;
		InsertNode(node);
		return node;
	}
	void RemoveNode(CPtrNodeTEST *node){
		if(node == first)
			first = node->next;
		if(node->prev)
			node->prev->next = node->next;
		if(node->next)
			node->next->prev = node->prev;
	}
	void DeleteNode(CPtrNodeTEST *node){
		RemoveNode(node);
		delete node;
	}
	void RemoveItem(void *item){
		CPtrNodeTEST *node, *next;
		for(node = first; node; node = next){
			next = node->next;
			if(node->item == item)
				DeleteNode(node);
		}
	}
	void Flush(void){
		CPtrNodeTEST *node, *next;
		for(node = first; node; node = next){
			next = node->next;
			DeleteNode(node);
		}
	}
};
// This records in which sector list a Physical is
class CEntryInfoNodeTEST
{
public:
	CPtrListTEST *list;		// list in sector
	CPtrNodeTEST *listnode;	// node in list
	CSector *sector;

	CEntryInfoNodeTEST *prev;
	CEntryInfoNodeTEST *next;

	void*
		CEntryInfoNodeTEST::operator new(size_t) {
		CEntryInfoNodeTEST* node = (CEntryInfoNodeTEST*)CPools::ms_pEntryInfoNodePool->New();
		assert(node);
		return node;
	}
	void
		CEntryInfoNodeTEST::operator delete(void* p, size_t) {
		CPools::ms_pEntryInfoNodePool->Delete((CEntryInfoNode*)p);
	}
};

class CEntryInfoListTEST
{
public:
	CEntryInfoNodeTEST *first;

	CEntryInfoListTEST(void) { first = nil; }
	~CEntryInfoListTEST(void) { Flush(); }
	CEntryInfoNodeTEST *InsertNode(CEntryInfoNodeTEST *node){
		node->prev = nil;
		node->next = first;
		if(first)
			first->prev = node;
		first = node;
		return node;
	}
	CEntryInfoNodeTEST *InsertItem(CPtrListTEST *list, CPtrNodeTEST *listnode, CSector *sect){
		CEntryInfoNodeTEST *node = new CEntryInfoNodeTEST;
		node->list = list;
		node->listnode = listnode;
		node->sector = sect;
		InsertNode(node);
		return node;
	}
	void RemoveNode(CEntryInfoNodeTEST *node){
		if(node == first)
			first = node->next;
		if(node->prev)
			node->prev->next = node->next;
		if(node->next)
			node->next->prev = node->prev;
	}
	void DeleteNode(CEntryInfoNodeTEST *node){
		RemoveNode(node);
		delete node;
	}
	void Flush(void){
		CEntryInfoNodeTEST *node, *next;
		for(node = first; node; node = next){
			next = node->next;
			DeleteNode(node);
		}
	}
};
class CPhysicalEx : public CPhysical
{
public:
static const CVector& LevelPos(eLevelName level)
{
	static CVector pos[4] = {
		CVector(1060.0f, -800.0f, 0.0f),
		CVector(1060.0f, -800.0f, 0.0f),
		CVector(350.0f, -624.0f, 0.0f),
		CVector(-670.0f, -511.0f, 0.0f)
	};
	return pos[level];
};
//static void
//MoveVehicleToSafety(CVehicle* pVehicle)
//{
//	if (pVehicle->m_nCreatedBy != MISSION_VEHICLE) {
//		CVector2D pos = LevelPos((eLevelName)CGame::currLevel).To2D();
//		int node = ThePaths.FindNodeClosestToCoors(CVector(pos.x, pos.y, 10.0f), PATH_CAR, 999999.9f, true, true);
//		CVector nodePos = ThePaths.FindNodeCoorsForScript(node);
//		float orientation = ThePaths.FindNodeOrientationForCarPlacement(node);
//		nodePos.x += 0.1f;
//		nodePos.y += 0.1f;
//		pVehicle->Teleport(nodePos + CVector(0.0f, 0.0f, pVehicle->GetDistanceFromCentreOfMassToBaseOfModel()));
//		CTheScripts::ClearSpaceForMissionEntity(nodePos, pVehicle);
//		pVehicle->AutoPilot.m_nCarMission = MISSION_CRUISE;
//		CCarCtrl::JoinCarWithRoadSystem(pVehicle);
//	}
//}
//
//static void
//MovePedToSafety(CPed* pPed)
//{
//	if (pPed->CharCreatedBy == RANDOM_CHAR) {
//		CVector2D pos = LevelPos(CGame::currLevel);
//		int node = ThePaths.FindNodeClosestToCoors(CVector(pos.x, pos.y, 10.0f), PATH_CAR, 999999.9f, true, true);
//		CVector nodePos = ThePaths.FindNodeCoorsForScript(node);
//		nodePos.x += 0.1f;
//		nodePos.y += 0.1f;
//		pPed->Teleport(nodePos + CVector(0.0f, 0.0f, pPed->GetDistanceFromCentreOfMassToBaseOfModel()));
//		CTheScripts::ClearSpaceForMissionEntity(nodePos, pPed);
//	}
//}
void RemoveAndAddEx(void)
{
	int x, xstart, xmid, xend;
	int y, ystart, ymid, yend;
	CSector* s;
	CPtrListTEST* list;

	CRect bounds = GetBoundRect();
	xstart = CWorld::GetSectorIndexX(bounds.left);
	xend = CWorld::GetSectorIndexX(bounds.right);
	xmid = CWorld::GetSectorIndexX((bounds.left + bounds.right) / 2.0f);
	ystart = CWorld::GetSectorIndexY(bounds.top);
	yend = CWorld::GetSectorIndexY(bounds.bottom);
	ymid = CWorld::GetSectorIndexY((bounds.top + bounds.bottom) / 2.0f);

	//if (xstart >= 0 || xend < NUMSECTORS_X || ystart >= 0 || yend < NUMSECTORS_Y)
		//return;
	CMatrix mat = GetMatrix();
	assert(xstart >= 0);
	assert(xend < NUMSECTORS_X);
	assert(ystart >= 0);
	assert(yend < NUMSECTORS_Y);

	// we'll try to recycle nodes from here
	CEntryInfoNodeTEST* next = (CEntryInfoNodeTEST*)m_entryInfoList.m_pLastEntry;

	for (y = ystart; y <= yend; y++)
		for (x = xstart; x <= xend; x++) {
			s = CWorld::GetSector(x, y);
			if (x == xmid && y == ymid) switch (m_nType) {
			case ENTITY_TYPE_VEHICLE:
				list = (CPtrListTEST*)&s->m_vehicleList;
				break;
			case ENTITY_TYPE_PED:
				list = (CPtrListTEST*)&s->m_pedList;
				break;
			case ENTITY_TYPE_OBJECT:
				list = (CPtrListTEST*)&s->m_objectList;
				break;
			}
			else switch (m_nType) {
			case ENTITY_TYPE_VEHICLE:
				list = (CPtrListTEST*)&s->m_vehicleOverlapList;
				break;
			case ENTITY_TYPE_PED:
				list = (CPtrListTEST*)&s->m_pedOverlapList;
				break;
			case ENTITY_TYPE_OBJECT:
				list = (CPtrListTEST*)&s->m_objectOverlapList;
				break;
			}
			if (next) {
				// If we still have old nodes, use them
				next->list->RemoveNode(next->listnode);
				list->InsertNode(next->listnode);
				next->list = list;
				next->sector = s;
				next = next->next;
			}
			else {
				CPtrNodeTEST* node = list->InsertItem(this);
				((CEntryInfoListTEST&)m_entryInfoList).InsertItem(list, node, s);
			}
		}

	// Remove old nodes we no longer need
	CEntryInfoNodeTEST* node;
	for (node = next; node; node = next) {
		next = node->next;
		node->list->DeleteNode(node->listnode);
		((CEntryInfoListTEST&)m_entryInfoList).DeleteNode(node);
	}
}

};

void
objecthooks(void)
{
	//injector::MakeJMP(0x495540, &CPhysicalEx::RemoveAndAddEx, true);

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
