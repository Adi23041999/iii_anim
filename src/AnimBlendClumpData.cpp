#include "iii_anim.h"

CAnimBlendClumpDataPS::CAnimBlendClumpDataPS(void) { ctor(); }

CAnimBlendClumpDataPS::~CAnimBlendClumpDataPS(void) { dtor(); }

void
CAnimBlendClumpDataPS::ctor(void)
{
	numFrames = 0;
	m_vecVelocity2d = nil;
	frames = nil;
	link.Init();
}

void
CAnimBlendClumpDataPS::dtor(void)
{
	link.Remove();
	if (frames)
		RwFreeAlign(frames);
}

void
CAnimBlendClumpDataPS::SetNumberOfFrames(int n)
{
	if (frames)
		RwFreeAlign(frames);
	numFrames = n;
	frames = (AnimBlendFrameData*)RwMallocAlign(numFrames * sizeof(AnimBlendFrameData), 64);
}

void
CAnimBlendClumpDataPS::ForAllFrames(void (*cb)(AnimBlendFrameData*, void*), void *arg)
{
	int i;
	for (i = 0; i < numFrames; i++)
		cb(&frames[i], arg);
}
