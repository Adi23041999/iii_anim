#include "iii_anim.h"
#include "XMLConfigure.h"
#include "CTheScripts.h"
#include "NodeName.h"
#include "CWorld.h"
#include "CCutsceneMgr.h"
#include "CTxdStore.h"
#include "CTimer.h"
#include "CFileMgr.h"

int useCutsceneHands = 1;

char *HAND_TXDSLOT_NAME = "hand";
char *HAND_TXD_PATH = "anim\\CSHands.txd";


WRAPPER void object_delete(void*) { EAXJMP(0x4BAEA0); }
WRAPPER void *object_nw(unsigned int) { EAXJMP(0x4BAE70); }

CCutsceneObject** GetCutsceneObjects() { return injector::ReadMemory<CCutsceneObject**>(0x404CC3); }

struct AtomicByNameData
{
	char name[256];
	RpAtomic *atomic;
};

struct HandInfo
{
	RpClump *clump;
	char *atomicName;
	char *fileName;
};

struct HandAnimInfo
{
	char *animFile;
	RpHAnimAnimation *anim;
};

HandAnimInfo handAnimDefs[MAX_GENDERS][MAX_HANDS] =
{
	{
		{ "anim\\SLhandWM.anm", NULL },
		{ "anim\\SRhandWM.anm", NULL }
	},

	{
		{ "anim\\SLhandWF.anm", NULL },
		{ "anim\\SRhandWF.anm", NULL }
	}
};

HandInfo handDefs[MAX_GENDERS][MAX_RACES][MAX_HANDS] =
{
	{
		{
			{ NULL, "SLhandPalmCM", "anim\\SLhandCM.dff" },
			{ NULL, "SRhandPalmCM", "anim\\SLhandCM.dff" }
		},

		{
			{ NULL, "SLhandPalmWM", "anim\\SLhandWM.dff" },
			{ NULL, "SRhandPalmWM", "anim\\SRhandWM.dff" }
		}
	},

	{
		{
			{ NULL, "SLhandPalmCF", "anim\\SLhandCF.dff" },
			{ NULL, "SRhandPalmCF", "anim\\SRhandCF.dff" }
		},

		{
			{ NULL, "SLhandPalmWF", "anim\\SLhandWF.dff" },
			{ NULL, "SRhandPalmWF", "anim\\SRhandWF.dff" }
		}
	}
};

HandInfo stickDefs[MAX_PROPS][MAX_HANDS] =
{
	{
		{ NULL, "SRhandPalmWF-Stick", "anim\\SRhandWFStick.dff" },
		{ NULL, "SRhandPalmWF-Stick", "anim\\SRhandWFStick.dff" }
	},

	{
		{ NULL, "SRhandPalmWF-Stick", "anim\\SRhandWFStick.dff" },
		{ NULL, "SRhandPalmWF-Stick", "anim\\SRhandWFStick.dff" }
	}
};

char *aHands[] =
{
	"SLhand",
	"SRhand"
};

std::vector<CCutsceneHandPS::HandInstance> CCutsceneHandPS::HandInstance::Instances[MAX_HANDS];

CCutsceneHandPS::HandInstance& CCutsceneHandPS::GetHand(int32 pedIndex, int32 handIndex)
{
	return CCutsceneHandPS::HandInstance::GetHandInstances(handIndex)[pedIndex];
}

template <typename T> void * func2ptr(T o)
{
	auto member = o;
	void*& ptr = (void*&)member;
	return ptr;
}

void *_CCutsceneHand_vtable[]  =
{
	func2ptr(&CCutsceneHandPS::hand_virtual_dtor),
	(void *)0x4951F0,
	(void *)0x4954B0,
	func2ptr(&CCutsceneHandPS::SetModelIndex),
	(void *)0x473E90,
	func2ptr(&CCutsceneHandPS::CreateRwObject),
	func2ptr(&CCutsceneHandPS::DeleteRwObject),
	(void *)0x495150,
	func2ptr(&CCutsceneHandPS::ProcessControl),
	(void *)0x4961A0,
	(void *)0x496F10,
	(void *)0x4BBDA0,
	func2ptr(&CCutsceneHandPS::PreRender),
	func2ptr(&CCutsceneHandPS::Render),
	(void *)0x4A7E70,
	(void *)0x4A7F00,
	(void *)0x405940,
	(void *)0x49F790
};

void CCutsceneHandPS::Init()
{
	const char *curfilename = "";
	printf("CCutsceneHand::Init\n");

	InitXML();
	if(!useCutsceneHands)
		return;
	InitialiseCharacters();

	int errors = 0;

	for(int g = 0; g < MAX_GENDERS; g++){
		for(int r = 0; r < MAX_RACES; r++){
			for(int h = 0; h < MAX_HANDS; h++){
				SetupTxd();
				curfilename = handDefs[g][r][h].fileName;
				RwStream *stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, curfilename);
				if(stream == NULL) goto cantopen;
				if(!RwStreamFindChunk(stream, rwID_CLUMP, NULL, NULL)) goto noclump;
				handDefs[g][r][h].clump = RpClumpStreamRead(stream);
				RwStreamClose(stream, NULL);
				errors |= handDefs[g][r][h].clump == NULL;
				assert(handDefs[g][r][h].clump);

				printf("RpClumpStreamRead: 0x%X, %s\n", (uintptr)handDefs[g][r][h].clump, curfilename);
			}
		}
	}

	for(int p = 0; p < MAX_PROPS; p++){
		for(int h = 0; h < MAX_HANDS; h++){
			SetupTxd();
			curfilename = stickDefs[p][h].fileName;
			RwStream *stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, curfilename);
			if(stream == NULL) goto cantopen;
			if(!RwStreamFindChunk(stream, rwID_CLUMP, NULL, NULL)) goto noclump;
			stickDefs[p][h].clump = RpClumpStreamRead(stream);
			RwStreamClose(stream, NULL);
			errors |= stickDefs[p][h].clump == NULL;
			assert(stickDefs[p][h].clump);

			printf("RpClumpStreamRead: 0x%X, %s\n", (uintptr)stickDefs[p][h].clump, curfilename);
		}
	}

	for(int g = 0; g < MAX_GENDERS; g++){
		for(int h = 0; h < MAX_HANDS; h++){
			curfilename = handAnimDefs[g][h].animFile;
			RwStream *stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, curfilename);
			if(stream == NULL) goto cantopen;
			if(!RwStreamFindChunk(stream, rwID_HANIMANIMATION, NULL, NULL)) goto noanim;
			handAnimDefs[g][h].anim = RpHAnimAnimationStreamRead(stream);
			RwStreamClose(stream, NULL);
			errors |= handAnimDefs[g][h].anim == NULL;
			assert(handAnimDefs[g][h].anim);

			printf("RpHAnimAnimationStreamRead: 0x%X, 0x%X %d %f %s\n", (uintptr)handAnimDefs[g][h].anim, (uintptr)handAnimDefs[g][h].anim->pFrames, handAnimDefs[g][h].anim->numFrames, handAnimDefs[g][h].anim->duration, curfilename);
		}
	}

	if(errors){
		MessageBox(NULL, "Could not load Cutscene hands, please put all needed files into the anim directory", "Error", MB_ICONERROR | MB_OK);
		exit(1);
	}
	return;
	static char errstr[256];
cantopen:
	snprintf(errstr, 256, "Could not open file %s, please put all needed files into the anim directory", curfilename);
	MessageBox(NULL, errstr, "Error", MB_ICONERROR | MB_OK);
	exit(1);
noclump:
	snprintf(errstr, 256, "Could not find clump in file %s, please put all needed files into the anim directory", curfilename);
	MessageBox(NULL, errstr, "Error", MB_ICONERROR | MB_OK);
	exit(1);
noanim:
	snprintf(errstr, 256, "Could not find animation in file %s, please put all needed files into the anim directory", curfilename);
	MessageBox(NULL, errstr, "Error", MB_ICONERROR | MB_OK);
	exit(1);
}

void CCutsceneHandPS::SetupTxd()
{
	int slot = CTxdStore::FindTxdSlot(HAND_TXDSLOT_NAME);
	if(slot == -1)
		slot = CTxdStore::AddTxdSlot(HAND_TXDSLOT_NAME);

	CTxdStore::LoadTxd(slot, HAND_TXD_PATH);
	CTxdStore::AddRef(slot);
	CTxdStore::SetCurrentTxd(slot);
}

void CCutsceneHandPS::DestroyTxd()
{
	int slut = CTxdStore::FindTxdSlot(HAND_TXDSLOT_NAME);
	if(slut != -1)
		CTxdStore::RemoveTxdSlot(slut);
}

static XmlLibrary::Parser *g_parser = NULL;
static XmlLibrary::Element *g_element = NULL;

void CCutsceneHandPS::InitXML()
{
	printf("CCutsceneHand::InitXML\n");

	const int xml_buff_size = 64000;

	if(g_parser == NULL){
		char *xml_buff = new char[xml_buff_size];

		if(xml_buff){
			int ret;
			ret = CFileMgr::LoadTextFile("data\\CutsceneHands.xml", (unsigned char*)xml_buff, xml_buff_size, "r");
			if(ret < 0){
				useCutsceneHands = 0;
				delete[] xml_buff;
				return;
			}
			g_parser = new XmlLibrary::Parser();
			g_element = &g_parser->Parse(xml_buff, xml_buff_size);

			delete[] xml_buff;
		}
	}
}

void CCutsceneHandPS::CleanUp()
{
	printf("CCutsceneHand::CleanUp\n");
	if(!useCutsceneHands)
		return;

	for(int g = 0; g < MAX_GENDERS; g++){
		for(int h = 0; h < MAX_HANDS; h++){
			if(handAnimDefs[g][h].anim){
				RpHAnimAnimationDestroy(handAnimDefs[g][h].anim);
				handAnimDefs[g][h].anim = NULL;
			}
			printf("RpHAnimAnimationDestroy: 0x%X, %s\n", (uintptr)handAnimDefs[g][h].anim, handAnimDefs[g][h].animFile);
		}
	}

	for(int g = 0; g < MAX_GENDERS; g++){
		for(int r = 0; r < MAX_RACES; r++){
			for(int h = 0; h < MAX_HANDS; h++){
				if(handDefs[g][r][h].clump){
					RpClumpDestroy(handDefs[g][r][h].clump);
					handDefs[g][r][h].clump = NULL;
				}
				printf("RpClumpDestroy: 0x%X, %s\n", (uintptr)handDefs[g][r][h].clump, handDefs[g][r][h].fileName);
			}
		}
	}

	for(int p = 0; p < MAX_PROPS; p++ ){
		for(int h = 0; h < MAX_HANDS; h++){
			if(stickDefs[p][h].clump){
				RpClumpDestroy(stickDefs[p][h].clump);
				stickDefs[p][h].clump = NULL;
			}
			printf("RpClumpDestroy: 0x%X, %s\n", (uintptr)stickDefs[p][h].clump, stickDefs[p][h].fileName);
		}
	}

	DestroyTxd();

	if(g_parser){
		delete g_parser;

		g_parser = NULL;
		g_element = NULL;
	}
}

void CCutsceneHandPS::HandInstance::Initialise()
{
	m_fAnimTime = 0.0f;

	m_vecScale.x = 1.0f;
	m_vecScale.y = 1.0f;
	m_vecScale.z = 1.0f;

	m_pAtomic = NULL;

	field_4 = 0;

	m_bHasHands = true;

	m_Color.r = 255;
	m_Color.g = 255;
	m_Color.b = 255;
	m_Color.a = 255;

	m_aName[0] = '\0';

	m_Gender = GENDER_MALE;
	m_Race = RACE_WHITE;
	m_Prop = PROP_NONE;
}

void CCutsceneHandPS::InitialiseCharacters()
{
	int32 maxPedModels = 0;
	for (int i = 0; i < CModelInfo::ms_modelInfoCount; i++) {
		CBaseModelInfo* mi = CModelInfo::GetModelInfo(i);
		if (mi && (mi->m_nType == MODEL_INFO_PED))
			maxPedModels = i;
	}

	for(int h = 0; h < MAX_HANDS; h++)
		HandInstance::GetHandInstances(h).resize(maxPedModels + 1, CCutsceneHandPS::HandInstance());
}

RwObject*
hideAtomicCB(RwObject *object, void *data)
{
	if(RwObjectGetType(object) == rpATOMIC){
		RpAtomic *atomic = (RpAtomic*)object;
		RpAtomicSetFlags(atomic, RpAtomicGetFlags(atomic) & ~rpATOMICRENDER);
	}
	return object;
}

RwObject*
showAtomicCB(RwObject *object, void *data)
{
	if(RwObjectGetType(object) == rpATOMIC){
		RpAtomic *atomic = (RpAtomic*)object;
		RpAtomicSetFlags(atomic, RpAtomicGetFlags(atomic) | rpATOMICRENDER);
	}
	return object;
}

void
SetAtomicVisibility(RwFrame *frame, bool visible)
{
	if(visible)
		RwFrameForAllObjects(frame, showAtomicCB, NULL);
	else
		RwFrameForAllObjects(frame, hideAtomicCB, NULL);
}

CCutsceneHandPS *CCutsceneHandPS::hand_ctor(CObject *object, Handedness hand)
{
	ctor(); // CCutsceneObject
	//vtable = _CCutsceneHand_vtable;
	SetVTable((CPlaceable*)this, _CCutsceneHand_vtable);

	ObjectExt *ext = getExt();
	ext->m_bIsSkinned = false;
	ext->m_pObject = (CCutsceneObjectPS *)object;
	ext->m_Hand = hand;
	ext->m_nPedIndex = object->m_nModelIndex;
	GetHand(ext->m_nPedIndex, ext->m_Hand).Initialise();

	char *name = ((CBaseModelInfoPS *)CModelInfo::GetModelInfo(object->m_nModelIndex))->GetModelName();

	strncpy(GetHand(ext->m_nPedIndex, ext->m_Hand).m_aName, name, 15);

	ext->m_bIsSkinned = IsClumpSkinned(object->m_pRwClump) != NULL;
	if(!ext->m_bIsSkinned){
		AnimBlendFrameData *frameData = RpAnimBlendClumpFindFramePS(object->m_pRwClump, aHands[ext->m_Hand]);

		ext->m_pHandFrame = frameData->m_pFrame;

		// hide regular hands
		// TODO: this may not be what we want. but this whole code is a mess.
		SetAtomicVisibility(ext->m_pHandFrame, false);

		AtomicByNameData atomicData;

		atomicData.atomic = NULL;
		atomicData.name[0] = '\0';

		Race race = GetHand(ext->m_nPedIndex, ext->m_Hand).m_Race;
		Prop prop = GetHand(ext->m_nPedIndex, ext->m_Hand).m_Prop;
		Gender gender = GetHand(ext->m_nPedIndex, ext->m_Hand).m_Gender;

		char *atomicName = NULL;
		if(GetHand(ext->m_nPedIndex, ext->m_Hand).m_Prop == PROP_STICK)
			atomicName = stickDefs[prop][ext->m_Hand].atomicName;
		else
			atomicName = handDefs[gender][race][ext->m_Hand].atomicName;

		strcpy(atomicData.name, atomicName);

		//wtf ? where is FindHandAtomicByName ?

		GetHand(ext->m_nPedIndex, ext->m_Hand).m_pAtomic = atomicData.atomic;

		if(GetHand(ext->m_nPedIndex, ext->m_Hand).m_pAtomic)
			RpAtomicSetFlags(GetHand(ext->m_nPedIndex, ext->m_Hand).m_pAtomic, RpAtomicGetFlags(GetHand(ext->m_nPedIndex, ext->m_Hand).m_pAtomic) & rpATOMICRENDER);

	}else{
		if(ext->m_pObject){
			if(ext->m_Hand == HANDEDNESS_LEFT)
				ext->m_pObject->SetRenderLeftHand(false);
			else if(ext->m_Hand == HANDEDNESS_RIGHT)
				ext->m_pObject->SetRenderRightHand(false);
		}
	}

	CTxdStore::PushCurrentTxd();
	int slot = CTxdStore::FindTxdSlot(HAND_TXDSLOT_NAME);
	CTxdStore::SetCurrentTxd(slot);
	CreateRwObject();
	CTxdStore::PopCurrentTxd();

	return this;
}

void CCutsceneHandPS::handdtor()
{
	//vtable = _CCutsceneHand_vtable;
	SetVTable((CPlaceable*)this, _CCutsceneHand_vtable);
	DeleteRwObject();
	GetHand(getExt()->m_nPedIndex, getExt()->m_Hand).Initialise();

	dtor(); // CCutsceneObject
}

CCutsceneHandPS *CCutsceneHandPS::hand_virtual_dtor(char flag)
{
	if(this){
		if(flag & 2)
			destroy_array(this, &CCutsceneHandPS::handdtor);
		else{
			//vtable = _CCutsceneHand_vtable;
			SetVTable((CPlaceable*)this, _CCutsceneHand_vtable);
			dtor(); // CCutsceneObject
			if(flag & 1)
				object_delete(this);
		}
	}

	return this;
}

void CCutsceneHandPS::SetModelIndex(unsigned int mi)
{
	m_nModelIndex = mi;
}

void CCutsceneHandPS::CreateRwObject()
{
	ObjectExt *ext = getExt();
	SetSkinnedModel(ext->m_nPedIndex,
					(Handedness)ext->m_Hand,
					GetHand(ext->m_nPedIndex, ext->m_Hand).m_Gender,
					GetHand(ext->m_nPedIndex, ext->m_Hand).m_Race,
					GetHand(ext->m_nPedIndex, ext->m_Hand).m_Stature,
					GetHand(ext->m_nPedIndex, ext->m_Hand).m_Prop );
}

void CCutsceneHandPS::DeleteRwObject()
{
	if(GetClump()){
		m_matrix.Detach();

		if(RwObjectGetType(GetClump()) == rpCLUMP)
			RpClumpDestroy(GetClump());
		m_pRwObject = NULL;
	}
}

void CCutsceneHandPS::ProcessControl()
{
	ObjectExt *ext = getExt();

	if(!ext->m_bIsSkinned){
		ConfigureForCharacter(ext->m_nPedIndex);
		
		RwMatrixSetIdentity(&m_matrix);

		//CMatrix mat1, mat2;
		//mat1 = CMatrix(RwFrameGetLTM(ext->m_pHandFrame), false);
		//CMatrix::mult(&mat2, &mat1, &this->matrix);
		//this->matrix.assign(&mat2);
		m_matrix = CMatrix(RwFrameGetLTM(ext->m_pHandFrame), false) * m_matrix;
	}else{
		ConfigureForCharacter(ext->m_nPedIndex);

		ext->m_pObject->EntityPS()->UpdateRpHAnim();
		ext->m_pObject->UpdateRwFrame();

		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ext->m_pObject->GetClump());
		int idx = RpHAnimIDGetIndexPS(hier, ext->m_Hand == HANDEDNESS_RIGHT ? BONE_SRhand : BONE_SLhand);
		if (idx < 0)
			return;
		RwMatrix *ltm = &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx];

		if(RwV3dLength(&ltm->pos) > 100.0f){ // wtf
			CMatrix mat1, mat2;
			RwMatrixSetIdentity(&m_matrix);

			//mat1 = CMatrix(ltm);
			//mat1.ctor(ltm, false);
			//CMatrix::mult(&mat2, &mat1, &this->matrix);
			//this->matrix.assign(&mat2);
			m_matrix = CMatrix(ltm, false) * m_matrix;
		}
	}

	HandInstance& hand = GetHand(ext->m_nPedIndex, ext->m_Hand);
	if(hand.m_pAtomic){
		RpHAnimHierarchy *hier = RpSkinAtomicGetHAnimHierarchy(hand.m_pAtomic);
		assert(hier);
		RpHAnimHierarchySetCurrentAnimTime(hier, hand.m_fAnimTime);
		RpHAnimHierarchyUpdateMatrices(hier);
	}

	((CCutsceneObjectPS*)this)->ProcessControl();
}

void CCutsceneHandPS::PreRender()
{
	//((CEntityPS*)this)->PreRender();
	plugin::CallMethod<0x474350, CEntity*>(this);
}

void CCutsceneHandPS::Render()
{
	ObjectExt *ext = getExt();
	HandInstance& hand = GetHand(ext->m_nPedIndex, ext->m_Hand);
	if(!hand.m_bHasHands)
		return;
	if(hand.m_pAtomic) //check it
		RpMaterialSetColor(RpGeometryGetMaterial(RpAtomicGetGeometry(hand.m_pAtomic), 0), (RwRGBA *)&hand.m_Color);

	RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(ext->m_pObject->GetClump());
	if(hier)
		RpHAnimHierarchyUpdateMatrices(hier);
	// not needed...
	//int idx = RpHAnimIDGetIndexPS(hier, ext->m_Hand == HANDEDNESS_RIGHT ? BONE_SRhand : BONE_SLhand);
	//RwMatrix *ltm = RpHAnimHierarchyGetMatrixArrayPS(hier);

	UpdateSkin();
	UpdateRwFrame();

	hier = RpSkinAtomicGetHAnimHierarchy(GetFirstAtomic(GetClump()));
	assert(hier);
	RpHAnimHierarchyUpdateMatrices(hier);

	//((CObject*)this)->Render();
	plugin::CallMethod<0x4BB1E0, CObject*>(this);
}

RwMatrix *CCutsceneHandPS::GetBoneMatrix(RpClump *clump, int bone)
{
	RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(clump);
	if(hier){
		int idx = RpHAnimIDGetIndexPS(hier, bone);
	
		if(idx < 0)
			return NULL;
		else
			return &RpHAnimHierarchyGetMatrixArrayPS(hier)[idx];
	}else{
		RwObjectAssociation assoc;
		assoc.name = (char*)ConvertBoneTag2BoneName(bone);
		assoc.out = NULL;
		CClumpModelInfoPS::FindFrameFromNameCB(RpClumpGetFrame(clump), &assoc);
		if(assoc.out)
			return RwFrameGetLTM(assoc.out);
		return NULL;
	}
}

void CCutsceneHandPS::CopyBoneMatrix(RpClump *clump, int bone, RwMatrix *out)
{
	if(GetBoneMatrix(clump, bone) != NULL)
		RwMatrixCopy(out, GetBoneMatrix(clump, bone));
}

void CCutsceneHandPS::UpdateSkin()
{
	ObjectExt *ext = getExt();
	HandInstance& hand = GetHand(ext->m_nPedIndex, ext->m_Hand);

	if(!ext->m_bIsSkinned){
		RwMatrixSetIdentity(&m_matrix);

		CMatrix mat1, mat2;
		//mat1.ctor(RwFrameGetLTM(ext->m_pHandFrame), false);
		//CMatrix::mult(&mat2, &mat1, &this->matrix);
		//this->matrix.assign(&mat2);
		//mat2.dtor();
		//mat1.dtor();
		m_matrix = CMatrix(RwFrameGetLTM(ext->m_pHandFrame), false) * m_matrix;
	}else{
		RwMatrixSetIdentity(&m_matrix);

		RwMatrix *b = GetBoneMatrix(ext->m_pObject->GetClump(), ext->m_Hand == HANDEDNESS_RIGHT ? BONE_SRhand : BONE_SLhand );
		if( b != NULL){
			//CMatrix mat1, mat2;
			//mat1.ctor(b, false);
			//CMatrix::mult(&mat2, &mat1, &this->matrix);
			//this->matrix.assign(&mat2);
			//mat2.dtor();
			//mat1.dtor();

			m_matrix = CMatrix(b, false) * m_matrix;
		}
	}

	RwV3d pos;
	RwMatrix mat;

	pos = hand.m_vecPos;

	CopyBoneMatrix(ext->m_pObject->GetClump(), ext->m_Hand == HANDEDNESS_RIGHT ? BONE_Slowerarmr : BONE_Slowerarml, &mat);

	mat.pos.x = 0.0f; mat.pos.y = 0.0f; mat.pos.z = 0.0f;

	RwMatrixUpdate(&mat);

	RwV3dTransformVectors(&pos, &pos, 1, &mat);

	RwMatrixTranslate(&RpClumpGetFrame(GetClump())->modelling, &pos, rwCOMBINEPOSTCONCAT);

	RwMatrixScale(&RpClumpGetFrame(GetClump())->modelling, (RwV3d *)&hand.m_vecScale, rwCOMBINEPRECONCAT);

	this->m_matrix.Update();

	if(hand.m_pAtomic)
		RpHAnimHierarchyUpdateMatrices(RpSkinAtomicGetHAnimHierarchy(hand.m_pAtomic));
}

void CCutsceneHandPS::SetSkinnedModel(int pedIndex, Handedness hand, Gender gender, Race race, Stature stature, Prop prop)
{
	if (this->m_pRwClump
		&& GetHand(pedIndex, hand).m_Gender == gender
		&& GetHand(pedIndex, hand).m_Race == race
		&& GetHand(pedIndex, hand).m_Prop == prop
		&& GetHand(pedIndex, hand).m_Stature == stature )
	{
		return;
	}

	GetHand(pedIndex, hand).m_Gender = gender;
	GetHand(pedIndex, hand).m_Race = race;
	GetHand(pedIndex, hand).m_Prop = prop;
	GetHand(pedIndex, hand).m_Stature = stature;

	if (this->m_pRwClump)
		((void (__thiscall *)(CCutsceneHandPS*))(*(void ***)this)[6])(this);

	if ( prop == PROP_STICK ){
		assert(stickDefs[prop][hand].clump);
		m_pRwObject = (RwObject*)RpClumpClone(stickDefs[prop][hand].clump);
	}else{
		assert(handDefs[gender][race][hand].clump);
		m_pRwObject = (RwObject*)RpClumpClone(handDefs[gender][race][hand].clump);
	}

	if ( RwObjectGetType(GetClump()) == rpCLUMP )
	{
		RwFrame *frame = RpClumpGetFrame(GetClump());
		RwMatrixSetIdentity(&frame->modelling);
		m_matrix.AttachRW(&frame->modelling, false);
	}

	AtomicByNameData atomicData;
	atomicData.atomic = NULL;
	atomicData.name[0] = '0';

	char *atomicName;
	if ( prop == PROP_STICK )
		atomicName = stickDefs[prop][hand].atomicName;
	else
		atomicName = handDefs[gender][race][hand].atomicName;

	strcpy(atomicData.name, atomicName);

	RpClumpForAllAtomics(GetClump(), FindHandAtomicByName, &atomicData);

	GetHand(pedIndex, hand).m_pAtomic = atomicData.atomic;

	InitialiseHandAnimation();
}

RpAtomic *CCutsceneHandPS::FindHandAtomicByName(RpAtomic *atomic, void *data)
{
	const char *nodeName = GetFrameNodeName(RpAtomicGetFrame(atomic));

	if ( !strcmp(((AtomicByNameData *)data)->name, nodeName) )
	{
		((AtomicByNameData *)data)->atomic = atomic;
		return NULL;
	}
	return atomic;
}

void CCutsceneHandPS::InitialiseHandAnimation()
{
	ObjectExt *ext = getExt();
	HandInstance& hand = GetHand(ext->m_nPedIndex, ext->m_Hand);
	RpHAnimHierarchy *hier = RpHAnimFrameGetHierarchy(RpAtomicGetFrame(hand.m_pAtomic));
	RpSkinAtomicSetHAnimHierarchy(hand.m_pAtomic, hier);
	RpHAnimHierarchySetCurrentAnim(hier, handAnimDefs[hand.m_Gender][ext->m_Hand].anim);
	RpHAnimHierarchySetCurrentAnimTime(hier, 0.0f);
}

void CCutsceneHandPS::ConfigureForCharacter(int id)
{
	XMLConfigure conf(*g_element, id);
	conf.Evaluate();

	HandState &hs = conf.GetHand((Handedness)getExt()->m_Hand);

	SetColour(hs);
	SetAnimationTime(hs);
	SetModel(hs);
	SetScale(hs);
	SetPosition(hs);
}

void CCutsceneHandPS::SetColour(HandState &hs)
{
	GetHand(getExt()->m_nPedIndex, getExt()->m_Hand).m_Color = hs.m_Color;
}

void CCutsceneHandPS::SetAnimationTime(HandState &hs)
{
	ObjectExt *ext = getExt();
	HandInstance& hand = GetHand(ext->m_nPedIndex, ext->m_Hand);
	if(hs.m_bIsAnimStatic)
		hand.m_fAnimTime = hs.m_fAnimTime;
	else if(!CTimer::m_CodePause)
		hand.m_fAnimTime = CCutsceneMgr::GetCutsceneTimeInMilleseconds() * 0.001f;
}

void CCutsceneHandPS::SetModel(HandState &hs)
{
	ObjectExt *ext = getExt();
	if(ext->m_bIsSkinned){
		GetHand(ext->m_nPedIndex, ext->m_Hand).m_bHasHands = !hs.m_Model.empty();

		if(ext->m_pObject){
			if(ext->m_Hand == HANDEDNESS_LEFT)
				ext->m_pObject->SetRenderLeftHand(GetHand(ext->m_nPedIndex, ext->m_Hand).m_bHasHands == false);
			else if(ext->m_Hand == HANDEDNESS_RIGHT )
				ext->m_pObject->SetRenderRightHand(GetHand(ext->m_nPedIndex, ext->m_Hand).m_bHasHands == false);
		}

		if(GetHand(ext->m_nPedIndex, ext->m_Hand).m_bHasHands){
			hs.m_Prop = (Prop)!stricmp(hs.m_Model.c_str(), XMLConfigure::HAND_MODEL_STICK);
			SetSkinnedModel(ext->m_nPedIndex, (Handedness)ext->m_Hand, hs.m_Gender, hs.m_Race, hs.m_Stature, hs.m_Prop);
		}
	}else{
		GetHand(ext->m_nPedIndex, ext->m_Hand).m_bHasHands = !hs.m_Model.empty();

		if(ext->m_pObject){
			if(ext->m_Hand == HANDEDNESS_LEFT)
				ext->m_pObject->SetRenderLeftHand(GetHand(ext->m_nPedIndex, ext->m_Hand).m_bHasHands == false);
			else if(ext->m_Hand == HANDEDNESS_RIGHT)
				ext->m_pObject->SetRenderRightHand(GetHand(ext->m_nPedIndex, ext->m_Hand).m_bHasHands == false);

			SetAtomicVisibility(ext->m_pHandFrame, GetHand(ext->m_nPedIndex, ext->m_Hand).m_bHasHands == false);
		}

		if(GetHand(ext->m_nPedIndex, ext->m_Hand).m_bHasHands){
			hs.m_Prop = (Prop)!stricmp(hs.m_Model.c_str(), XMLConfigure::HAND_MODEL_STICK);
			SetSkinnedModel(ext->m_nPedIndex, (Handedness)ext->m_Hand, hs.m_Gender, hs.m_Race, hs.m_Stature, hs.m_Prop);
		}
	}
}

void CCutsceneHandPS::SetScale(HandState &hs)
{
	GetHand(getExt()->m_nPedIndex, getExt()->m_Hand).m_vecScale = hs.m_vecScale;
}

void CCutsceneHandPS::SetPosition(HandState &hs)
{
	GetHand(getExt()->m_nPedIndex, getExt()->m_Hand).m_vecPos = hs.m_vecPos;
}

int CCutsceneHandPS::GetModelIndexFromName(const std::string &name)
{
	int32 numPeds = HandInstance::GetHandInstances(HANDEDNESS_LEFT).size();
	assert(numPeds == HandInstance::GetHandInstances(HANDEDNESS_RIGHT).size());

	for (int p = 0; p < numPeds; p++)
	{
		int hands = 0;
		for (int h = 0; h < MAX_HANDS; h++)
		{
			if (!stricmp(GetHand(p, h).m_aName, name.c_str()))
			{
				++hands;
			}
		}
		if (hands >= MAX_HANDS)
			return p;

	}

	return -1;
}

bool CCutsceneHandPS::IsCutsceneRunning(const std::string &name)
{
	if ( !stricmp(CCutsceneMgr::ms_cutsceneName, name.c_str()) )
		return true;

	if ( CTheScripts::pActiveScripts )
	{
		for ( CRunningScript *sc = CTheScripts::pActiveScripts; sc; sc = sc->m_pNext )
		{
			if ( !stricmp(sc->m_szName, name.c_str()) )
				return true;
		}
	}

	return false;
}

/*
static void __declspec(naked) LoadCutsceneData_hook()
{
	__asm
	{
		pushad
		call CCutsceneHand::Init
		popad
	}

	EAXJMP(0x479100);
}
*/

__declspec(naked) char * cutscene_strcpy(char * d, const char * s)
{
	EAXJMP(0x5A0920);
}

static char * LoadCutsceneData_hook(char * d, const char * s)
{
	char *r = cutscene_strcpy(d, s);
	
	CCutsceneHandPS::Init();
	
	return r;
}

static void __declspec(naked) DeleteCutsceneData_hook()
{
	__asm
	{
		pushad
		call CCutsceneHandPS::CleanUp
		popad
	}

	EAXJMP(0x4A1150);
}

void _AddCutsceneHand(CObject *object, int mi)
{
	CCutsceneHandPS *hand1 = (CCutsceneHandPS *)object_nw(sizeof(CCutsceneHandPS));
	if(hand1)
		hand1->hand_ctor(object, CCutsceneHandPS::HANDEDNESS_RIGHT);
	else
		hand1 = NULL;
	assert(hand1);
	hand1->SetModelIndex(mi);
	CWorld::Add(hand1);

	CCutsceneObject** cutsceneObjects = GetCutsceneObjects();
	cutsceneObjects[CCutsceneMgr::ms_numCutsceneObjs++] = (CCutsceneObject*)hand1;
	

	CCutsceneHandPS *hand2 = (CCutsceneHandPS *)object_nw(sizeof(CCutsceneHandPS));
	if(hand2)
		hand2->hand_ctor(object, CCutsceneHandPS::HANDEDNESS_LEFT);
	else
		hand2 = NULL;
	assert(hand2);
	hand2->SetModelIndex(mi);
	CWorld::Add(hand2);
	cutsceneObjects[CCutsceneMgr::ms_numCutsceneObjs++] = (CCutsceneObject*)hand2;
}

CObject *AddCutsceneHead_hook(CObject *object, int mi)
{
	auto r = CCutsceneMgr::AddCutsceneHead(object, mi);
	if(useCutsceneHands)
		_AddCutsceneHand(object, mi);
	return r;
}


static RpAtomic*
GetAtomicByNameCB(RpAtomic *atomic, void *data)
{
	AtomicByNameData *info = (AtomicByNameData*)data;
	const char *nodeName = GetFrameNodeName(RpAtomicGetFrame(atomic));
	if(strcmpi(nodeName, info->name) == 0){
		info->atomic = atomic;
		return NULL;
	}
	return atomic;
}

RpAtomic*
GetAtomicByName(RpClump *clump, char *name)
{
	AtomicByNameData info;
	strcpy(info.name, name);
	info.atomic = NULL;
	RpClumpForAllAtomics(clump, GetAtomicByNameCB, &info);
	return info.atomic;
}

void
ToggleObjectRendering(char *name, char *atmname)
{
	CBaseModelInfo *info = CModelInfo::GetModelInfo(name, NULL);
	if(info){
		RpClump *clump = ((RpClump *(__thiscall *)(CBaseModelInfo *))(*(void ***)info)[5])(info);
		if(clump){
			RpAtomic *atomic = GetAtomicByName(clump, atmname);
			if(atomic)
				RpAtomicSetFlags(atomic, RpAtomicGetFlags(atomic) ^ rpATOMICRENDER);
		}
	}
}

void _hideObjs()
{
	if(!useCutsceneHands)
		return;

	// Hiding by name because atomic indices aren't reliable
	if(CCutsceneMgr::ms_cutsceneProcessing){
		if(CCutsceneHandPS::IsCutsceneRunning("D4_GTA2"))
			ToggleObjectRendering("d4props", "stick");

		if(CCutsceneHandPS::IsCutsceneRunning("A6_BAIT"))
			ToggleObjectRendering("whip", "stick");
	}
	if(CCutsceneHandPS::IsCutsceneRunning("A7_ETG") || CCutsceneHandPS::IsCutsceneRunning("A8_PS"))
		ToggleObjectRendering("whip", "stick");
}

static void __declspec(naked) hideObjsCutscene_Hook()
{
	__asm
	{
		call _hideObjs
		retn
	}
}

void handhooks(void)
{
	//InjectHook(0x4046BF, LoadCutsceneData_hook, PATCH_CALL); //fucked up with modloader
	//InjectHook(0x4046AE, LoadCutsceneData_hook, PATCH_CALL);
	static auto CCutsceneMgr__LoadCutsceneData_Hands = safetyhook::create_mid(0x4046C9, +[](SafetyHookContext& regs)
		{
			CCutsceneHandPS::Init();
		});

	static auto CCutsceneMgr__DeleteCutsceneData_Hands = safetyhook::create_mid(0x4049A5, +[](SafetyHookContext& regs)
		{
			CCutsceneHandPS::CleanUp();
		});
	//InjectHook(0x4049A5, DeleteCutsceneData_hook, PATCH_CALL);

	static auto AddCutsceneHandHead_Hand = safetyhook::create_mid(0x447505, +[](SafetyHookContext& regs)
		{
			CObject* object = (CObject*)regs.eax;
			int32 mi = regs.ebx;
			if (useCutsceneHands)
				_AddCutsceneHand(object, mi);
		});
	//InjectHook(0x447505, AddCutsceneHead_hook, PATCH_CALL);

	static auto CCutsceneMgr__FinishCutscene_HideObjs = safetyhook::create_mid(0x40519A, +[](SafetyHookContext& regs)
		{
			_hideObjs();
		});
	//InjectHook(0x4051A2, hideObjsCutscene_Hook, PATCH_JUMP);
	static auto CCutsceneMgr__LoadCutsceneData_HideObjs = safetyhook::create_mid(0x4048C7, +[](SafetyHookContext& regs)
		{
			_hideObjs();
		});
	//InjectHook(0x4048D3, hideObjsCutscene_Hook, PATCH_JUMP);
}
