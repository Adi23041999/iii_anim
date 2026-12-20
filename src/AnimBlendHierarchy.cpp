#include "iii_anim.h"

CAnimBlendHierarchyPS::CAnimBlendHierarchyPS(void)
{
	sequences = nil;
	numSequences = 0;
	compressed = 0;
	totalLength = 0.0f;
	linkPtr = nil;
}

void
CAnimBlendHierarchyPS::dtor(void) { }

CAnimBlendHierarchyPS::~CAnimBlendHierarchyPS(void) { }

void
CAnimBlendHierarchyPS::Shutdown(void)
{
	RemoveAnimSequences();
	compressed = 0;
	linkPtr = nil;
}

void
CAnimBlendHierarchyPS::SetName(const char *name)
{
	strncpy(this->name, name, 24);
}

void
CAnimBlendHierarchyPS::CalcTotalTime(void)
{
	int i, j;
	totalLength = 0.0f;

	for(i = 0; i < numSequences; i++){
		float seqTime = 0.0f;
		for(j = 0; j < sequences[i].numFrames; j++)
			seqTime += sequences[i].GetKeyFrame(j)->deltaTime;
		totalLength = Max(totalLength, seqTime);
	}
}

void
CAnimBlendHierarchyPS::RemoveQuaternionFlips(void)
{
	int i;

	for(i = 0; i < numSequences; i++)
		sequences[i].RemoveQuaternionFlips();
}

void
CAnimBlendHierarchyPS::RemoveAnimSequences(void)
{
	//if(this->sequences)
	//	destroy_array(this->sequences, &CAnimBlendSequence::dtor);
	//this->numSequences = 0;

	delete[] sequences;
	sequences = nil;
	numSequences = 0;
}

void
CAnimBlendHierarchyPS::Uncompress(void)
{
	if(totalLength == 0.0f)
		CalcTotalTime();
	compressed = 0;
}

void
CAnimBlendHierarchyPS::RemoveUncompressedData(void)
{
	compressed = 1;
}
