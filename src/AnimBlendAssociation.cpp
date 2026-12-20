#include "iii_anim.h"
#include <float.h>

int &CAnimBlendAssociation_VTable = *(int*)0x5EA02C;

CAnimBlendAssociationPS::CAnimBlendAssociationPS(void) { ctor(); }
CAnimBlendAssociationPS::CAnimBlendAssociationPS(CAnimBlendAssociationPS &a)
{
	ctor();
	this->Init(a);
}
#ifdef ADAPTHIERARCHY
CAnimBlendAssociationPS::CAnimBlendAssociationPS(CAnimBlendAssociationPS &a, RpClump *clump)
{
	ctor();
	this->CopyForClump(a, clump);
}
#endif
CAnimBlendAssociationPS::~CAnimBlendAssociationPS(void) { dtor(); }

void
CAnimBlendAssociationPS::ctor(void)
{
	this->vtable = &CAnimBlendAssociation_VTable;
	nodes = nil;
	blendAmount = 1.0f;
	blendDelta = 0.0f;
	currentTime = 0.0f;
	speed = 1.0f;
	timeStep = 0.0f;
	animId = -1;
	flags = 0;
	callbackType = CB_NONE;
	link.Init();
}

void
CAnimBlendAssociationPS::dtor(void)
{
	this->vtable = &CAnimBlendAssociation_VTable;	//?
	FreeAnimBlendNodeArray();
	link.Remove();
}

void
CAnimBlendAssociationPS::Init(RpClump* clump, CAnimBlendHierarchyPS* hier)
{
	int i;
	AnimBlendFrameData *frame;

	CAnimBlendClumpDataPS *clumpData = *RPANIMBLENDCLUMPDATA(clump);
	numNodes = clumpData->numFrames;
	AllocateAnimBlendNodeArray(numNodes);
	for(i = 0; i < numNodes; i++)
		nodes[i].association = this;
	hierarchy = hier;

	// Init every node from a sequence and a Clump frame
	// NB: This is where the order of nodes is defined
	for(i = 0; i < hier->numSequences; i++){
		CAnimBlendSequencePS *seq = &hier->sequences[i];
		if (seq->boneTag == -1)
			frame = RpAnimBlendClumpFindFramePS(clump, seq->name);
		else
			frame = RpAnimBlendClumpFindBonePS(clump, seq->boneTag);
		//frame = RpAnimBlendClumpFindFramePS(clump, seq->name);
		if(frame && seq->numFrames > 0)
			nodes[frame - clumpData->frames].sequence = seq;
	}
}

void
CAnimBlendAssociationPS::Init(CAnimBlendAssociationPS& assoc)
{
	int i;

	hierarchy = assoc.hierarchy;
	numNodes = assoc.numNodes;
	flags = assoc.flags;
	animId = assoc.animId;
	AllocateAnimBlendNodeArray(numNodes);
	for(i = 0; i < numNodes; i++){
		nodes[i] = assoc.nodes[i];
		nodes[i].association = this;
	}
}

#ifdef ADAPTHIERARCHY
// Copy the BlendAssoc in such a way that it can work with a different frame hierarchy
void
CAnimBlendAssociationPS::CopyForClump(CAnimBlendAssociationPS &anim, RpClump *clump)
{
	CAnimBlendClumpDataPS *clumpData = *RWPLUGINOFFSET(CAnimBlendClumpDataPS*, clump, ClumpOffset);

	this->hierarchy = anim.hierarchy;
	this->numNodes = clumpData->numFrames;
	this->flags = anim.flags;
	this->animId = anim.animId;
	this->nodes = (CAnimBlendNodePS*)RwMallocAlign((sizeof(CAnimBlendNodePS)*this->numNodes + 0x3F)&~0x3F, 64);
	for(int i = 0; i < this->numNodes; i++){
		this->nodes[i].Init();
		this->nodes[i].association = this;
	}

	CAnimBlendHierarchyPS *hier = anim.hierarchy;
	AnimBlendFrameData *frameData;
	for(int i = 0; i < anim.hierarchy->numSequences; i++){
		CAnimBlendSequencePS *seq = &anim.hierarchy->sequences[i];
		frameData = RpAnimBlendClumpFindFramePS(clump, seq->name);
		if(frameData && seq->numFrames > 0){
			int n = frameData - clumpData->frames;
			this->nodes[n].sequence = seq;
		}
	}
}
#endif

void
CAnimBlendAssociationPS::AllocateAnimBlendNodeArray(int n)
{
	this->nodes = (CAnimBlendNodePS*)RwMallocAlign((sizeof(CAnimBlendNodePS)*this->numNodes + 0x3F)&~0x3F, 64);
	for(int i = 0; i < this->numNodes; i++)
		this->nodes[i].Init();
}

void
CAnimBlendAssociationPS::FreeAnimBlendNodeArray(void)
{
	assert(nodes != nil);
	RwFreeAlign(nodes);
}

void
CAnimBlendAssociationPS::SetCurrentTime(float time)
{
	int i;

	for(currentTime = time; currentTime >= hierarchy->totalLength; currentTime -= hierarchy->totalLength)
		if (!IsRepeating()) {
			currentTime = hierarchy->totalLength;
			break;
		}

	CAnimManagerPS::UncompressAnimation(hierarchy);
#ifdef ANIM_COMPRESSION
	// strangely PC has this but android doesn't
	if(hierarchy->keepCompressed){
		for(i = 0; i < numNodes; i++)
			if(nodes[i].sequence)
				nodes[i].SetupKeyFrameCompressed();
	}else
#endif
	{
		for(i = 0; i < numNodes; i++)
			if(nodes[i].sequence)
				nodes[i].FindKeyFrame(currentTime);
	}
}

void
CAnimBlendAssociationPS::SyncAnimation(CAnimBlendAssociationPS *anim)
{
	this->SetCurrentTime(anim->currentTime / anim->hierarchy->totalLength * this->hierarchy->totalLength);
}

void
CAnimBlendAssociationPS::Start(float time)
{
	flags |= ASSOC_RUNNING;
	SetCurrentTime(time);
}

void
CAnimBlendAssociationPS::SetBlend(float amount, float delta)
{
	blendAmount = amount;
	blendDelta = delta;
}

void
CAnimBlendAssociationPS::SetDeleteCallback(void (*cb)(CAnimBlendAssociationPS*, void*), void* arg)
{
	callbackType = CB_DELETE;
	callback = cb;
	callbackArg = arg;
}

void
CAnimBlendAssociationPS::SetFinishCallback(void (*cb)(CAnimBlendAssociationPS*, void*), void* arg)
{
	callbackType = CB_FINISH;
	callback = cb;
	callbackArg = arg;
}

void
CAnimBlendAssociationPS::dtor2(char flag)
{
	if(this)
		if(flag & 2)
			destroy_array(this, &CAnimBlendAssociationPS::dtor);
		else{
			dtor();
			if(flag & 1)
				gtadelete(this);
		}
}

bool
CAnimBlendAssociationPS::UpdateTime(float timeDelta, float relSpeed)
{
	if(!IsRunning())
		return true;

	timeStep = (flags & ASSOC_MOVEMENT ? relSpeed*hierarchy->totalLength : speed) * timeDelta;
	currentTime += timeStep;

	if(currentTime >= hierarchy->totalLength){
		// Ran past end

		if(IsRepeating())
			currentTime -= hierarchy->totalLength;
		else{
			currentTime = hierarchy->totalLength;
			flags &= ~ASSOC_RUNNING;
			if(flags & ASSOC_FADEOUTWHENDONE){
				flags |= ASSOC_DELETEFADEDOUT;
				blendDelta = -4.0f;
			}
			if(callbackType == CB_FINISH){
				callbackType = CB_NONE;
				callback(this, callbackArg);
			}
		}
	}
	return true;
}

bool
CAnimBlendAssociationPS::UpdateBlend(float timeDelta)
{
	blendAmount += blendDelta * timeDelta;

	if(blendAmount <= 0.0f && blendDelta < 0.0f){
		// We're faded out and are not fading in
		blendAmount = 0.0f;
		blendDelta = Max(0.0f, blendDelta);
		if(flags & ASSOC_DELETEFADEDOUT){
			if(callbackType == CB_FINISH || callbackType == CB_DELETE)
				callback(this, callbackArg);
			//delete this;
			(*(void(__thiscall**)(CAnimBlendAssociationPS*, int))this->vtable)(this, 1);
			return false;
		}
	}

	if(blendAmount > 1.0f){
		// Maximally faded in, clamp values
		blendAmount = 1.0f;
		blendDelta = Min(0.0f, blendDelta);
	}

	return true;
}
