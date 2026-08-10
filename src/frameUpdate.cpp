#include "iii_anim.h"

void
FrameUpdateCallBackWith3dVelocityExtractionNonSkinned(AnimBlendFrameData* frame, void* arg)
{
	CVector vec, pos(0.0f, 0.0f, 0.0f);
	CQuaternionPS q, rot(0.0f, 0.0f, 0.0f, 0.0f);
	float totalBlendAmount = 0.0f;
	CVector trans(0.0f, 0.0f, 0.0f);
	CVector cur(0.0f, 0.0f, 0.0f);
	CVector end(0.0f, 0.0f, 0.0f);
	bool looped = false;
	RwMatrix *mat = RwFrameGetMatrix(frame->m_pFrame);
	CAnimBlendNodePS **node;
	AnimBlendFrameUpdateDataPS *updateData = (AnimBlendFrameUpdateDataPS*)arg;

	if(updateData->foobar)
		for(node = updateData->nodes; *node; node++)
			if((*node)->sequence && (*node)->association->IsPartial())
				totalBlendAmount += (*node)->association->blendAmount;

	for(node = updateData->nodes; *node; node++)
		if((*node)->sequence && (*node)->sequence->HasTranslation()){
			if((*node)->association->HasTranslation()){
				(*node)->GetCurrentTranslation(vec, 1.0f-totalBlendAmount);
				cur += vec;
			}
		}

	for(node = updateData->nodes; *node; node++){
		if((*node)->sequence){
			bool nodelooped = (*node)->Update(vec, q, 1.0f-totalBlendAmount);
#ifdef FIX_BUGS
			if(DotProduct(rot, q) < 0.0f)
				rot -= q;
			else
#endif
				rot += q;
			if((*node)->sequence->HasTranslation()){
				pos += vec;
				if((*node)->association->HasTranslation()){
					trans += vec;
					looped |= nodelooped;
					if(nodelooped){
						(*node)->GetEndTranslation(vec, 1.0f-totalBlendAmount);
						end += vec;
					}
				}
			}
		}
		++*node;
	}

	if((frame->m_nFlags & IGNORE_ROTATION) == 0){
		RwMatrixSetIdentity(mat);
		rot.Normalise();
		rot.Get(mat);
	}

	if((frame->m_nFlags & IGNORE_TRANSLATION) == 0){
		*gpAnimBlendClump->m_vecVelocity3d = trans - cur;
		if(looped)
			*gpAnimBlendClump->m_vecVelocity3d += end;
		mat->pos.x = (pos - trans).x + frame->m_vecResetPos.x;
		mat->pos.y = (pos - trans).y + frame->m_vecResetPos.y;
		mat->pos.z = (pos - trans).z + frame->m_vecResetPos.z;
	}
	RwMatrixUpdate(mat);
}

void
FrameUpdateCallBackWithVelocityExtractionNonSkinned(AnimBlendFrameData* frame, void* arg)
{
	CVector vec, pos(0.0f, 0.0f, 0.0f);
	CQuaternionPS q, rot(0.0f, 0.0f, 0.0f, 0.0f);
	float totalBlendAmount = 0.0f;
	float transx = 0.0f, transy = 0.0f;
	float curx = 0.0f, cury = 0.0f;
	float endx = 0.0f, endy = 0.0f;
	bool looped = false;
	RwMatrix *mat = RwFrameGetMatrix(frame->m_pFrame);
	CAnimBlendNodePS **node;
	AnimBlendFrameUpdateDataPS *updateData = (AnimBlendFrameUpdateDataPS*)arg;

	if(updateData->foobar)
		for(node = updateData->nodes; *node; node++)
			if((*node)->sequence && (*node)->association->IsPartial())
				totalBlendAmount += (*node)->association->blendAmount;

	for(node = updateData->nodes; *node; node++)
		if((*node)->sequence && (*node)->sequence->HasTranslation()){
			if((*node)->association->HasTranslation()){
				(*node)->GetCurrentTranslation(vec, 1.0f-totalBlendAmount);
				cury += vec.y;
				if((*node)->association->HasXTranslation())
					curx += vec.x;
			}
		}

	for(node = updateData->nodes; *node; node++){
		if((*node)->sequence){
			bool nodelooped = (*node)->Update(vec, q, 1.0f-totalBlendAmount);
#ifdef FIX_BUGS
			if(DotProduct(rot, q) < 0.0f)
				rot -= q;
			else
#endif
				rot += q;
			if((*node)->sequence->HasTranslation()){
				pos += vec;
				if((*node)->association->HasTranslation()){
					transy += vec.y;
					if((*node)->association->HasXTranslation())
						transx += vec.x;
					looped |= nodelooped;
					if(nodelooped){
						(*node)->GetEndTranslation(vec, 1.0f-totalBlendAmount);
						endy += vec.y;
						if((*node)->association->HasXTranslation())
							endx += vec.x;
					}
				}
			}
		}
		++*node;
	}

	if((frame->m_nFlags & IGNORE_ROTATION) == 0){
		RwMatrixSetIdentity(mat);
		rot.Normalise();
		rot.Get(mat);
	}

	if((frame->m_nFlags & IGNORE_TRANSLATION) == 0){
		gpAnimBlendClump->m_vecVelocity2d->x = transx - curx;
		gpAnimBlendClump->m_vecVelocity2d->y = transy - cury;
		if(looped){
			gpAnimBlendClump->m_vecVelocity2d->x += endx;
			gpAnimBlendClump->m_vecVelocity2d->y += endy;
		}
		mat->pos.x = pos.x - transx;
		mat->pos.y = pos.y - transy;
		mat->pos.z = pos.z;
		if(mat->pos.z >= -0.8f) {
			if(mat->pos.z < -0.4f)
				mat->pos.z += (2.5f * mat->pos.z + 2.0f) * frame->m_vecResetPos.z;
			else
				mat->pos.z += frame->m_vecResetPos.z;
		}
		mat->pos.x += frame->m_vecResetPos.x;
		mat->pos.y += frame->m_vecResetPos.y;
	}
	RwMatrixUpdate(mat);
}

void
FrameUpdateCallBackNonSkinnedPS(AnimBlendFrameData *frame, void *arg)
{
	CVector vec, pos(0.0f, 0.0f, 0.0f);
	CQuaternionPS q, rot(0.0f, 0.0f, 0.0f, 0.0f);
	float totalBlendAmount = 0.0f;
	RwMatrix* mat = RwFrameGetMatrix(frame->m_pFrame);
	CAnimBlendNodePS** node;
	AnimBlendFrameUpdateDataPS* updateData = (AnimBlendFrameUpdateDataPS*)arg;

	if (frame->m_nFlags & VELOCITY_EXTRACTION &&
		gpAnimBlendClump->m_vecVelocity2d) {
		if (frame->m_nFlags & VELOCITY_EXTRACTION_3D)
			FrameUpdateCallBackWith3dVelocityExtractionNonSkinned(frame, arg);
		else
			FrameUpdateCallBackWithVelocityExtractionNonSkinned(frame, arg);
		return;
	}

	if (updateData->foobar)
		for (node = updateData->nodes; *node; node++)
			if ((*node)->sequence && (*node)->association->IsPartial())
				totalBlendAmount += (*node)->association->blendAmount;

	for (node = updateData->nodes; *node; node++) {
		if ((*node)->sequence) {
			(*node)->Update(vec, q, 1.0f - totalBlendAmount);
			if ((*node)->sequence->HasTranslation())
				pos += vec;
#ifdef FIX_BUGS
			if (DotProduct(rot, q) < 0.0f)
				rot -= q;
			else
#endif
				rot += q;
		}
		++ * node;
	}

	if ((frame->m_nFlags & IGNORE_ROTATION) == 0) {
		RwMatrixSetIdentity(mat);
		rot.Normalise();
		rot.Get(mat);
	}

	if ((frame->m_nFlags & IGNORE_TRANSLATION) == 0) {
		mat->pos.x = pos.x;
		mat->pos.y = pos.y;
		mat->pos.z = pos.z;
		mat->pos.x += frame->m_vecResetPos.x;
		mat->pos.y += frame->m_vecResetPos.y;
		mat->pos.z += frame->m_vecResetPos.z;
	}
	RwMatrixUpdate(mat);
}


void
FrameUpdateCallBackWith3dVelocityExtractionSkinned(AnimBlendFrameData* frame, void* arg)
{
	CVector vec, pos(0.0f, 0.0f, 0.0f);
	CQuaternionPS q, rot(0.0f, 0.0f, 0.0f, 0.0f);
	float totalBlendAmount = 0.0f;
	CVector trans(0.0f, 0.0f, 0.0f);
	CVector cur(0.0f, 0.0f, 0.0f);
	CVector end(0.0f, 0.0f, 0.0f);
	bool looped = false;
	RpHAnimStdInterpFrame *xform = frame->m_pAnimFrame;
	CAnimBlendNodePS **node;
	AnimBlendFrameUpdateDataPS *updateData = (AnimBlendFrameUpdateDataPS*)arg;

	if(updateData->foobar)
		for(node = updateData->nodes; *node; node++)
			if((*node)->sequence && (*node)->association->IsPartial())
				totalBlendAmount += (*node)->association->blendAmount;

	for(node = updateData->nodes; *node; node++)
		if((*node)->sequence && (*node)->sequence->HasTranslation()){
			if((*node)->association->HasTranslation()){
				(*node)->GetCurrentTranslation(vec, 1.0f-totalBlendAmount);
				cur += vec;
			}
		}

	for(node = updateData->nodes; *node; node++){
		if((*node)->sequence){
			bool nodelooped = (*node)->Update(vec, q, 1.0f-totalBlendAmount);
#ifdef FIX_BUGS
			if(DotProduct(rot, q) < 0.0f)
				rot -= q;
			else
#endif
				rot += q;
			if((*node)->sequence->HasTranslation()){
				pos += vec;
				if((*node)->association->HasTranslation()){
					trans += vec;
					looped |= nodelooped;
					if(nodelooped){
						(*node)->GetEndTranslation(vec, 1.0f-totalBlendAmount);
						end += vec;
					}
				}
			}
		}
		++*node;
	}

	if((frame->m_nFlags & IGNORE_ROTATION) == 0){
		rot.Normalise();
		xform->q.imag.x = rot.x;
		xform->q.imag.y = rot.y;
		xform->q.imag.z = rot.z;
		xform->q.real = rot.w;
	}

	if((frame->m_nFlags & IGNORE_TRANSLATION) == 0){
		*gpAnimBlendClump->m_vecVelocity3d = trans - cur;
		if(looped)
			*gpAnimBlendClump->m_vecVelocity3d += end;
		xform->t.x = (pos - trans).x + frame->m_vecResetPos.x;
		xform->t.y = (pos - trans).y + frame->m_vecResetPos.y;
		xform->t.z = (pos - trans).z + frame->m_vecResetPos.z;
	}
}

void
FrameUpdateCallBackWithVelocityExtractionSkinned(AnimBlendFrameData *frame, void *arg)
{
	CVector vec, pos(0.0f, 0.0f, 0.0f);
	CQuaternionPS q, rot(0.0f, 0.0f, 0.0f, 0.0f);
	float totalBlendAmount = 0.0f;
	float transx = 0.0f, transy = 0.0f;
	float curx = 0.0f, cury = 0.0f;
	float endx = 0.0f, endy = 0.0f;
	bool looped = false;
	RpHAnimStdInterpFrame *xform = frame->m_pAnimFrame;
	CAnimBlendNodePS **node;
	AnimBlendFrameUpdateDataPS *updateData = (AnimBlendFrameUpdateDataPS*)arg;

	if(updateData->foobar)
		for(node = updateData->nodes; *node; node++)
			if((*node)->sequence && (*node)->association->IsPartial())
				totalBlendAmount += (*node)->association->blendAmount;

	for(node = updateData->nodes; *node; node++)
		if((*node)->sequence && (*node)->sequence->HasTranslation()){
			if((*node)->association->HasTranslation()){
				(*node)->GetCurrentTranslation(vec, 1.0f-totalBlendAmount);
				cury += vec.y;
				if((*node)->association->HasXTranslation())
					curx += vec.x;
			}
		}

	for(node = updateData->nodes; *node; node++){
		if((*node)->sequence){
			bool nodelooped = (*node)->Update(vec, q, 1.0f-totalBlendAmount);
#ifdef FIX_BUGS
			if(DotProduct(rot, q) < 0.0f)
				rot -= q;
			else
#endif
				rot += q;
			if((*node)->sequence->HasTranslation()){
				pos += vec;
				if((*node)->association->HasTranslation()){
					transy += vec.y;
					if((*node)->association->HasXTranslation())
						transx += vec.x;
					looped |= nodelooped;
					if(nodelooped){
						(*node)->GetEndTranslation(vec, 1.0f-totalBlendAmount);
						endy += vec.y;
						if((*node)->association->HasXTranslation())
							endx += vec.x;
					}
				}
			}
		}
		++*node;
	}

	if((frame->m_nFlags & IGNORE_ROTATION) == 0){
		rot.Normalise();
		xform->q.imag.x = rot.x;
		xform->q.imag.y = rot.y;
		xform->q.imag.z = rot.z;
		xform->q.real = rot.w;
	}

	if((frame->m_nFlags & IGNORE_TRANSLATION) == 0){
		gpAnimBlendClump->m_vecVelocity2d->x = transx - curx;
		gpAnimBlendClump->m_vecVelocity2d->y = transy - cury;
		if(looped){
			gpAnimBlendClump->m_vecVelocity2d->x += endx;
			gpAnimBlendClump->m_vecVelocity2d->y += endy;
		}
		xform->t.x = pos.x - transx;
		xform->t.y = pos.y - transy;
		xform->t.z = pos.z;
		if(xform->t.z >= -0.8f) {
			if(xform->t.z < -0.4f)
				xform->t.z += (2.5f * xform->t.z + 2.0f) * frame->m_vecResetPos.z;
			else
				xform->t.z += frame->m_vecResetPos.z;
		}
		xform->t.x += frame->m_vecResetPos.x;
		xform->t.y += frame->m_vecResetPos.y;
	}
}

void
FrameUpdateCallBackSkinnedPS(AnimBlendFrameData *frame, void *arg)
{
	// TODO: Note: this has a bug in re3
	// no posBlendAmount and wrong IGNORE_TRANSLATION check at the end of the function
	CVector vec, pos(0.0f, 0.0f, 0.0f);
	CQuaternionPS q, rot(0.0f, 0.0f, 0.0f, 0.0f);
	float totalBlendAmount = 0.0f, posBlendAmount = 0.0f;
	RpHAnimStdInterpFrame *xform = frame->m_pAnimFrame;
	CAnimBlendNodePS **node;
	AnimBlendFrameUpdateDataPS *updateData = (AnimBlendFrameUpdateDataPS*)arg;

	if(frame->m_nFlags & VELOCITY_EXTRACTION &&
	   gpAnimBlendClump->m_vecVelocity2d){
		if(frame->m_nFlags & VELOCITY_EXTRACTION_3D)
			FrameUpdateCallBackWith3dVelocityExtractionSkinned(frame, arg);
		else
			FrameUpdateCallBackWithVelocityExtractionSkinned(frame, arg);
		return;
	}

	if(updateData->foobar)
		for(node = updateData->nodes; *node; node++)
			if((*node)->sequence && (*node)->association->IsPartial())
				totalBlendAmount += (*node)->association->blendAmount;

	for(node = updateData->nodes; *node; node++){
		if((*node)->sequence){
			(*node)->Update(vec, q, 1.0f-totalBlendAmount);
			if((*node)->sequence->HasTranslation()) {
				pos += vec;
				posBlendAmount += (*node)->association->blendAmount;
			}
#ifdef FIX_BUGS
			if(DotProduct(rot, q) < 0.0f)
				rot -= q;
			else
#endif
				rot += q;
		}
		++*node;
	}

	if((frame->m_nFlags & IGNORE_ROTATION) == 0){
		rot.Normalise();
		xform->q.imag.x = rot.x;
		xform->q.imag.y = rot.y;
		xform->q.imag.z = rot.z;
		xform->q.real = rot.w;
	}

	if ((frame->m_nFlags & IGNORE_TRANSLATION) == 0) {
		xform->t.x = posBlendAmount * pos.x + frame->m_vecResetPos.x * (1.0f - posBlendAmount);
		xform->t.y = posBlendAmount * pos.y + frame->m_vecResetPos.y * (1.0f - posBlendAmount);
		xform->t.z = posBlendAmount * pos.z + frame->m_vecResetPos.z * (1.0f - posBlendAmount);
	}
}
