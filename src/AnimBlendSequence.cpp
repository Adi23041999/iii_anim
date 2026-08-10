#include "iii_anim.h"

int &CAnimBlendSequence_VTable = *(int*)0x5EA060;

CAnimBlendSequencePS::CAnimBlendSequencePS(void) { ctor(); }

CAnimBlendSequencePS::~CAnimBlendSequencePS(void) { dtor(); }

void
CAnimBlendSequencePS::ctor(void)
{
	this->vtable = &CAnimBlendSequence_VTable;
	type = 0;
	numFrames = 0;
	keyFrames = nil;
	keyFramesCompressed = nil;
#ifdef PED_SKIN
	boneTag = -1;
#endif
}

void
CAnimBlendSequencePS::dtor(void)
{
	this->vtable = &CAnimBlendSequence_VTable;
	if (keyFrames)
		RwFree(keyFrames);
	if (keyFramesCompressed)
		RwFree(keyFramesCompressed);
}

void
CAnimBlendSequencePS::dtor2(char flag)
{
	if(this)
		if(flag & 2)
			destroy_array(this, &CAnimBlendSequencePS::dtor);
		else{
			dtor();
			if(flag & 1)
				gtadelete(this);
		}
}

void
CAnimBlendSequencePS::SetName(const char *name)
{
	strncpy(this->name, name, 24);
}

void
CAnimBlendSequencePS::SetBoneTag(int tag)
{
	this->boneTag = tag;
}

void
CAnimBlendSequencePS::SetNumFrames(int numFrames, bool translation)
{
	int sz;

	if(translation){
		sz = sizeof(KeyFrameTransPS);
		type |= KF_ROT | KF_TRANS;
	}else{
		sz = sizeof(KeyFramePS);
		type |= KF_ROT;
	}
	keyFrames = RwMalloc(sz * numFrames);
	this->numFrames = numFrames;
}

void
CAnimBlendSequencePS::RemoveQuaternionFlips(void)
{
	int i;
	CQuaternionPS last;
	KeyFramePS *frame;

	if(numFrames < 2)
		return;

	frame = GetKeyFrame(0);
	last = frame->rotation;
	for(i = 1; i < numFrames; i++){
		frame = GetKeyFrame(i);
		if(DotProduct(last, frame->rotation) < 0.0f)
			frame->rotation = -frame->rotation;
		last = frame->rotation;
	}
}
