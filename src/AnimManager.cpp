#include "iii_anim.h"
#include <fstream>
#include <filesystem>
#include "CFileMgr.h"

AnimAssocDefinitionPS *&CAnimManagerPS::ms_aAnimAssocDefinitions = *(AnimAssocDefinitionPS**)(0x4035B7 + 3);
CAnimBlock *CAnimManagerPS::ms_aAnimBlocks = (CAnimBlock*)0x6F01A0;
CAnimBlendHierarchyPS *&CAnimManagerPS::ms_aAnimations = *(CAnimBlendHierarchyPS**)(0x4033C7 + 1);
int &CAnimManagerPS::ms_numAnimBlocks = *(int*)0x885AF8;
int &CAnimManagerPS::ms_numAnimations = *(int*)0x8E2DD4;
CAnimBlendAssocGroupPS*& CAnimManagerPS::ms_aAnimAssocGroups = *(CAnimBlendAssocGroupPS**)0x8F583C;
#ifdef VCASSOCGROUP
std::unordered_map<uintptr, tAnimBlendAssocGroupEx> CAnimManagerPS::ms_aAnimAssocGroupsEx = {};
#endif
CLinkListPS<CAnimBlendHierarchyPS*> &CAnimManagerPS::ms_animCache = *(CLinkListPS<CAnimBlendHierarchyPS*>*)0x9414DC;
std::unordered_map<short, std::unordered_map<short, CVector>> weaponModelOffsets;

std::string GamePath(const char* path)
{
	std::string gamePath;
	gamePath.resize(256);
	GetModuleFileName(nullptr, &gamePath[0], gamePath.size());
	gamePath = gamePath.c_str();
	size_t lastSlash = gamePath.find_last_of("\\/");
	if (lastSlash != std::string::npos)
		return gamePath.substr(0, lastSlash) + "\\" + path;
	return "";
}

void
CAnimManagerPS::Initialise(void)
{
	auto path = GamePath("data\\weaponOffsets.dat");
	std::ifstream file(path); // lets do this here
	std::string line;
	short modelIndex = -1;

	while (std::getline(file, line))
	{
		if (line.empty() || line[0] == '#')
			continue;
		line.erase(std::remove_if(line.begin(), line.end(), [](auto c) { return c == ','; }), line.end());
		std::string prefix = "MODEL ";
		if (line.compare(0, prefix.length(), prefix) == 0) {
			line = line.substr(prefix.length());
			sscanf_s(line.c_str(), "%hd", &modelIndex);
			continue;
		}

		prefix = "PED ";
		if (line.compare(0, prefix.length(), prefix) == 0) {
			line = line.substr(prefix.length());
			short pedModelIndex = -1;
			if (modelIndex < -1)
				continue;
			sscanf_s(line.c_str(), "%hd", &pedModelIndex);
			if (pedModelIndex < -1)
				continue;
			auto& offset = weaponModelOffsets[modelIndex][pedModelIndex];
			sscanf_s(line.c_str(), "%hd %f %f %f", &pedModelIndex, &offset.x, &offset.y, &offset.z);
			continue;
		}
	}
	ms_numAnimations = 0;
	ms_numAnimBlocks = 0;
	ms_animCache.Init(nNumAnimGroups);
}

void
CAnimManagerPS::Shutdown(void)
{
	for(int i = 0; i < CAnimManagerPS::ms_numAnimations; i++) {
		CAnimBlendHierarchyPS& anim = CAnimManagerPS::ms_aAnimations[i];
		anim.Shutdown();
	}
	ms_animCache.Shutdown();
	if(CAnimManagerPS::ms_aAnimAssocGroups) {
		delete[] CAnimManagerPS::ms_aAnimAssocGroups;//destroy_array(CAnimManager::ms_aAnimAssocGroups, &CAnimBlendAssocGroup::dtor);
#ifdef VCASSOCGROUP
		CAnimManagerPS::ms_aAnimAssocGroupsEx.clear();
#endif // VCASSOCGROUP
	}
}

void
CAnimManagerPS::UncompressAnimation(CAnimBlendHierarchyPS* hier)
{
	if(!hier->compressed){
		if(hier->linkPtr){
			hier->linkPtr->Remove();
			ms_animCache.head.Insert(hier->linkPtr);
		}
	}else{
		CLinkPS<CAnimBlendHierarchyPS*> *link = ms_animCache.Insert(hier);
		if(link == nil){
			ms_animCache.tail.prev->item->RemoveUncompressedData();
			ms_animCache.Remove(ms_animCache.tail.prev);
			link = ms_animCache.Insert(hier);
		}
		hier->linkPtr = link;
		hier->Uncompress();
	}
}

CAnimBlock*
CAnimManagerPS::GetAnimationBlock(const char *name)
{
	for(int i = 0; i < CAnimManagerPS::ms_numAnimBlocks; i++)
		if(lcstrcmp(CAnimManagerPS::ms_aAnimBlocks[i].szName, name) == 0)
			return &CAnimManagerPS::ms_aAnimBlocks[i];
	return NULL;
}

CAnimBlendHierarchyPS*
CAnimManagerPS::GetAnimation(const char *name, CAnimBlock *animBlock)
{
	CAnimBlendHierarchyPS *anim = &CAnimManagerPS::ms_aAnimations[animBlock->startAnimation];
	for(int i = 0; i < animBlock->animationCount; i++){
		if(lcstrcmp(anim->name, name) == 0)
			return anim;
		anim++;
	}
	return NULL;
}

const char *
CAnimManagerPS::GetAnimGroupName(int i)
{
	return CAnimManagerPS::ms_aAnimAssocDefinitions[i].name;
}

CAnimBlendAssociationPS*
CAnimManagerPS::CreateAnimAssociation(int groupId, int animId)
{
	return CAnimManagerPS::ms_aAnimAssocGroups[groupId].CopyAnimation(animId);
}

#ifdef ADAPTHIERARCHY
CAnimBlendAssociationPS*
CAnimManagerPS::CreateAnimAssociation(int groupId, int animId, RpClump *clump)
{
	return CAnimManagerPS::ms_aAnimAssocGroups[groupId].CopyAnimation(animId, clump);
}
#endif

CAnimBlendAssociationPS*
CAnimManagerPS::GetAnimAssociation(int groupId, int animId)
{
	CAnimBlendAssocGroupPS& group = CAnimManagerPS::ms_aAnimAssocGroups[groupId];
	return group.GetAnimation(animId);
}

CAnimBlendAssociationPS*
CAnimManagerPS::GetAnimAssociation(int groupId, const char *name)
{
	return CAnimManagerPS::ms_aAnimAssocGroups[groupId].GetAnimation(name);
}

CAnimBlendAssociationPS*
CAnimManagerPS::AddAnimation(RpClump *clump, int groupId, int animId)
{
#ifdef ADAPTHIERARCHY
	CAnimBlendAssociationPS *anim = CAnimManagerPS::CreateAnimAssociation(groupId, animId, clump);
#else
	CAnimBlendAssociationPS *anim = CAnimManagerPS::CreateAnimAssociation(groupId, animId);
#endif
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);
	if(anim->IsMovement()){
		CAnimBlendAssociationPS *syncanim = nil;
		CAnimBlendLink *link;
		for(link = clumpData->link.next; link; link = link->next){
			syncanim = CAnimBlendAssociationPS::FromLink(link);
			if(syncanim->IsMovement())
				break;
		}
		if(link){
			anim->SyncAnimation(syncanim);
			anim->flags |= ASSOC_RUNNING;
		}else
			anim->Start(0.0f);
	}else
		anim->Start(0.0f);

	clumpData->link.Prepend(&anim->link);
	return anim;
}

CAnimBlendAssociationPS*
CAnimManagerPS::AddAnimationAndSync(RpClump *clump, CAnimBlendAssociationPS *syncanim, int groupId, int animId)
{
#ifdef ADAPTHIERARCHY
	CAnimBlendAssociationPS *anim = CAnimManagerPS::CreateAnimAssociation(groupId, animId, clump);
#else
	CAnimBlendAssociationPS *anim = CAnimManagerPS::CreateAnimAssociation(groupId, animId);
#endif
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);
	if (anim->IsMovement() && syncanim){
		anim->SyncAnimation(syncanim);
		anim->flags |= ASSOC_RUNNING;
	}else
		anim->Start(0.0f);

	clumpData->link.Prepend(&anim->link);
	return anim;
}

CAnimBlendAssociationPS*
CAnimManagerPS::BlendAnimation(RpClump *clump, int groupId, int animId, float delta)
{
	int removePrevAnim = 0;
	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);
	CAnimBlendAssociationPS *anim = GetAnimAssociation(groupId, animId);
	bool isMovement = anim->IsMovement();
	bool isPartial = anim->IsPartial();
	CAnimBlendLink *link;
	CAnimBlendAssociationPS *found = nil, *movementAnim = nil;
	for(link = clumpData->link.next; link; link = link->next){
		anim = CAnimBlendAssociationPS::FromLink(link);
		if(isMovement && anim->IsMovement())
			movementAnim = anim;
		if(anim->animId == animId)
			found = anim;
		else{
			if(isPartial == anim->IsPartial()){
				if(anim->blendAmount > 0.0f){
					float blendDelta = -delta*anim->blendAmount;
					if(blendDelta < anim->blendDelta || !isPartial)
						anim->blendDelta = blendDelta;
				}else{
					anim->blendDelta = -1.0f;
				}
				anim->flags |= ASSOC_DELETEFADEDOUT;
				removePrevAnim = 1;
			}
		}
	}
	if(found){
		found->blendDelta = (1.0f - found->blendAmount)*delta;
		if(!found->IsRunning() && found->currentTime == found->hierarchy->totalLength)
			found->Start(0.0f);
	}else{
		found = AddAnimationAndSync(clump, movementAnim, groupId, animId);
		if(!removePrevAnim && !isPartial){
			found->blendAmount = 1.0f;
			return found;
		}
		found->blendAmount = 0.0f;
		found->blendDelta = delta;
	}
	UncompressAnimation(found->hierarchy);
	return found;
}

void
CAnimManagerPS::LoadAnimFiles(void)
{
	CAnimManagerPS::LoadAnimFile("ANIM\\PED.IFP");
	//void *mem = gta_nw(sizeof(CAnimBlendAssocGroup) * nNumAnimGroups + 8);
	//CAnimManager::ms_aAnimAssocGroups = (CAnimBlendAssocGroup *)construct_array(
	//	mem, &CAnimBlendAssocGroup::ctor, &CAnimBlendAssocGroup::dtor,
	//	sizeof(CAnimBlendAssocGroup), nNumAnimGroups);
	ms_aAnimAssocGroups = new CAnimBlendAssocGroupPS[nNumAnimGroups];

	for(int32 i = 0; i < nNumAnimGroups; i++){
		CBaseModelInfoPS* model = (CBaseModelInfoPS*)CModelInfo::GetModelInfo(CAnimManagerPS::ms_aAnimAssocDefinitions[i].modelIndex);
		//CClumpModelInfo* mi = (CClumpModelInfo*)model;
		//RpClump *clump = (RpClump*)mi->CreateInstance();
		RpClump* clump = ((RpClump * (__thiscall*)(void*)) (*(void***)model)[3])(model);
		RpAnimBlendClumpInitPS(clump);
		CAnimBlendAssocGroupPS* group = &ms_aAnimAssocGroups[i];
		const AnimAssocDefinitionPS *def = &ms_aAnimAssocDefinitions[i];
#ifdef VCASSOCGROUP
		tAnimBlendAssocGroupEx groupEx;
		groupEx.groupId = i;
		groupEx.firstAnimId = def->animDescs[0].animId;
		ms_aAnimAssocGroupsEx.emplace((uintptr)group, groupEx);
#endif
		group->CreateAssociations(def->blockName, clump, def->animNames, def->numAnims);
		for(int32 j = 0; j < group->numAssociations; j++)
			group->GetAnimation(def->animDescs[j].animId)->flags |= def->animDescs[j].flags;
#ifdef PED_SKIN
		// forgot on xbox/android
		if(IsClumpSkinned(clump))
			RpClumpForAllAtomics(clump, AtomicRemoveAnimFromSkinCBPS, nil);
#endif
		RpClumpDestroy(clump);
	}
}

void
CAnimManagerPS::LoadAnimFile(const char *filename)
{
	int fd;
	fd = CFileMgr::OpenFile(filename, "rb");
	assert(fd > 0);
	LoadAnimFile(fd, true);
	CFileMgr::CloseFile(fd);
}

void
CAnimManagerPS::LoadAnimFile(int fd, bool compress)
{
	#define ROUNDSIZE(x) if((x) & 3) (x) += 4 - ((x)&3)
	struct IfpHeader {
		char ident[4];
		uint32 size;
	};
	IfpHeader anpk, info, name, dgan, cpan, anim;
	int numANPK;
	char buf[256];
	int i, j, k, l;
	float *fbuf = (float*)buf;

	CFileMgr::Read(fd, (char*)&anpk, sizeof(IfpHeader));
	if(!faststrncmp(anpk.ident, "ANLF", 4)) {
		ROUNDSIZE(anpk.size);
		CFileMgr::Read(fd, buf, anpk.size);
		numANPK = *(int*)buf;
	} else if(!faststrncmp(anpk.ident, "ANPK", 4)) {
		CFileMgr::Seek(fd, -8, 1);
		numANPK = 1;
	}

	for(i = 0; i < numANPK; i++){
		// block name
		CFileMgr::Read(fd, (char*)&anpk, sizeof(IfpHeader));
		ROUNDSIZE(anpk.size);
		CFileMgr::Read(fd, (char*)&info, sizeof(IfpHeader));
		ROUNDSIZE(info.size);
		CFileMgr::Read(fd, buf, info.size);
		CAnimBlock *animBlock = &ms_aAnimBlocks[ms_numAnimBlocks++];
		strncpy(animBlock->szName, buf+4, 24);
		animBlock->animationCount = *(int*)buf;

		animBlock->startAnimation = ms_numAnimations;

		for(j = 0; j < animBlock->animationCount; j++){
			CAnimBlendHierarchyPS *hier = &ms_aAnimations[ms_numAnimations++];

			// animation name
			CFileMgr::Read(fd, (char*)&name, sizeof(IfpHeader));
			ROUNDSIZE(name.size);
			CFileMgr::Read(fd, buf, name.size);
			hier->SetName(buf);

			// DG info has number of nodes/sequences
			CFileMgr::Read(fd, (char*)&dgan, sizeof(IfpHeader));
			ROUNDSIZE(dgan.size);
			CFileMgr::Read(fd, (char*)&info, sizeof(IfpHeader));
			ROUNDSIZE(info.size);
			CFileMgr::Read(fd, buf, info.size);
			hier->numSequences = *(int*)buf;
			hier->sequences = new CAnimBlendSequencePS[hier->numSequences];

			CAnimBlendSequencePS *seq = hier->sequences;
			for(k = 0; k < hier->numSequences; k++, seq++){
				// Each node has a name and key frames
				CFileMgr::Read(fd, (char*)&cpan, sizeof(IfpHeader));
				ROUNDSIZE(dgan.size);
				CFileMgr::Read(fd, (char*)&anim, sizeof(IfpHeader));
				ROUNDSIZE(anim.size);
				CFileMgr::Read(fd, buf, anim.size);
				int numFrames = *(int*)(buf+28);
				seq->SetName(buf);
#ifdef PED_SKIN
				if(anim.size == 44)
					seq->SetBoneTag(*(int*)(buf+40));
#endif
				if(numFrames == 0)
					continue;

				bool hasScale = false;
				bool hasTranslation = false;
				CFileMgr::Read(fd, (char*)&info, sizeof(info));
				if(!faststrncmp(info.ident, "KRTS", 4)) {
					hasScale = true;
					seq->SetNumFrames(numFrames, true);
				}else if(!faststrncmp(info.ident, "KRT0", 4)) {
					hasTranslation = true;
					seq->SetNumFrames(numFrames, true);
				}else if(!faststrncmp(info.ident, "KR00", 4)){
					seq->SetNumFrames(numFrames, false);
				}

				for(l = 0; l < numFrames; l++){
					if(hasScale){
						CFileMgr::Read(fd, buf, 0x2C);
						CQuaternionPS rot(fbuf[0], fbuf[1], fbuf[2], fbuf[3]);
						rot.Invert();
						CVector trans(fbuf[4], fbuf[5], fbuf[6]);

						KeyFrameTransPS *kf = (KeyFrameTransPS*)seq->GetKeyFrame(l);
						kf->rotation = rot;
						kf->translation = trans;
						// scaling ignored
						kf->deltaTime = fbuf[10];	// absolute time here
					}else if(hasTranslation){
						CFileMgr::Read(fd, buf, 0x20);
						CQuaternionPS rot(fbuf[0], fbuf[1], fbuf[2], fbuf[3]);
						rot.Invert();
						CVector trans(fbuf[4], fbuf[5], fbuf[6]);

						KeyFrameTransPS *kf = (KeyFrameTransPS*)seq->GetKeyFrame(l);
						kf->rotation = rot;
						kf->translation = trans;
						kf->deltaTime = fbuf[7];	// absolute time here
					}else{
						CFileMgr::Read(fd, buf, 0x14);
						CQuaternionPS rot(fbuf[0], fbuf[1], fbuf[2], fbuf[3]);
						rot.Invert();

						KeyFramePS *kf = (KeyFramePS*)seq->GetKeyFrame(l);
						kf->rotation = rot;
						kf->deltaTime = fbuf[4];	// absolute time here
					}
				}

				// convert absolute time to deltas
				for(l = seq->numFrames-1; l > 0; l--){
					KeyFramePS *kf1 = seq->GetKeyFrame(l);
					KeyFramePS *kf2 = seq->GetKeyFrame(l-1);
					kf1->deltaTime -= kf2->deltaTime;
				}
			}

			hier->RemoveQuaternionFlips();
			if(compress)
				hier->RemoveUncompressedData();
			else
				hier->CalcTotalTime();
		}
	}
}

void
CAnimManagerPS::RemoveLastAnimFile(void)
{
	int i;
	ms_numAnimBlocks--;
	ms_numAnimations = ms_aAnimBlocks[ms_numAnimBlocks].startAnimation;
	for(i = 0; i < ms_aAnimBlocks[ms_numAnimBlocks].animationCount; i++)
		ms_aAnimations[ms_aAnimBlocks[ms_numAnimBlocks].startAnimation + i].RemoveAnimSequences();
}
