#include "iii_anim.h"
#include "CGeneral.h"
#include "CCamera.h"

class CCamEx : public CCam
{
public:
	bool Using3rdPersonMouseCam(void);
};
WRAPPER bool CCamEx::Using3rdPersonMouseCam(void) { EAXJMP(0x457460); }

inline RwMatrix*
GetBoneMatrix(CPed* ped, int32 bone)
{
	RpHAnimHierarchy* hier = GetAnimHierarchyFromSkinClump(ped->m_pRwClump);
	int idx = RpHAnimIDGetIndexPS(hier, bone);
	RwMatrix* mats = RpHAnimHierarchyGetMatrixArrayPS(hier);
	return &mats[idx];
}
inline RwMatrix*
GetComponentMatrix(CPed* ped, int32 node)
{
	return GetBoneMatrix(ped, ped->m_apFrames[node]->m_nNodeId);
}

void
CPedIKPS::GetComponentPosition(RwV3d& pos, uint32 node)
{
	RwFrame *f;
	RwMatrix *mat;

#ifdef PED_SKIN
	if(IsClumpSkinned(m_pPed->m_pRwClump)){
		pos = GetComponentMatrix(m_pPed, node)->pos;
	}else
#endif
	{
		f = m_pPed->m_apFrames[node]->m_pFrame;
		mat = RwFrameGetMatrix(f);
		pos = mat->pos;

		for (f = RwFrameGetParent(f); f; f = RwFrameGetParent(f))
			RwV3dTransformPoints(&pos, &pos, 1, RwFrameGetMatrix(f));
	}
}

void
CPedIKPS::ExtractYawAndPitchLocalSkinned(AnimBlendFrameData *node, float *yaw, float *pitch)
{
	RwMatrix *mat = RwMatrixCreate();
	RtQuatConvertToMatrix(&node->m_pAnimFrame->q, mat);
	ExtractYawAndPitchLocal(mat, yaw, pitch);
	RwMatrixDestroy(mat);
}

void
CPedIKPS::RotateHead(void)
{
	RtQuat *q = &m_pPed->m_apFrames[PED_HEAD]->m_pAnimFrame->q;
	RtQuatRotatePS(q, &XaxisIK, RADTODEG(m_sHead.m_fYaw), rwCOMBINEREPLACE);
	RtQuatRotatePS(q, &ZaxisIK, RADTODEG(m_sHead.m_fPitch), rwCOMBINEPOSTCONCAT);
	m_pPed->bDontAcceptIKLookAts = true;
}

int
CPedIKPS::LookInDirection(float targetYaw, float targetPitch)
{
	bool success = true;
	float yaw, pitch;
#ifdef PED_SKIN
	if (IsClumpSkinned(m_pPed->m_pRwClump)) {
		if (!(m_pPed->m_apFrames[PED_HEAD]->m_nFlags & IGNORE_ROTATION)) {
			m_pPed->m_apFrames[PED_HEAD]->m_nFlags |= IGNORE_ROTATION;
			//RwMatrix* m = GetComponentMatrix(m_pPed, PED_NECK);
			RwMatrix* m = GetBoneMatrix(m_pPed, BONE_Storso);
			m_sHead.m_fYaw = Atan2(-m->at.y, -m->at.x);
			m_sHead.m_fYaw -= m_pPed->m_fHeadingCurrent;
			m_sHead.m_fYaw = CGeneral::LimitRadianAngle(m_sHead.m_fYaw);
			float up = Clamp(m->up.z, -1.0f, 1.0f);
			m_sHead.m_fPitch = Atan2(-up, Sqrt(1.0f - SQR(-up)));
		}

		//RwMatrix* m = GetComponentMatrix(m_pPed, PED_NECK);
		// parent of head is torso
		RwMatrix* m = GetBoneMatrix(m_pPed, BONE_Storso);
		yaw = CGeneral::LimitRadianAngle(Atan2(-m->at.y, -m->at.x));
		float up = Clamp(m->up.z, -1.0f, 1.0f);
		pitch = Atan2(-up, Sqrt(1.0f - SQR(-up)));
		float headYaw = CGeneral::LimitRadianAngle(targetYaw - (yaw + m_sTorso.m_fYaw));
		float headPitch = CGeneral::LimitRadianAngle(targetPitch - pitch) * Cos(Min(Abs(headYaw), HALFPI));

		eLimbMoveStatus headStatus = (eLimbMoveStatus)MoveLimb(m_sHead, headYaw, headPitch, ms_headInfo);
		if (headStatus == ANGLES_SET_TO_MAX)
			success = false;

		if (headStatus != ANGLES_SET_EXACTLY && !bLookaroundHeadOnly)
			if (MoveLimb(m_sTorso, CGeneral::LimitRadianAngle(targetYaw - m_pPed->m_fHeadingCurrent), targetPitch, ms_torsoInfo))
				success = true;

		RotateHead();

		if (!bLookaroundHeadOnly)
			RotateTorso(m_pPed->m_apFrames[PED_TORSO], &m_sTorso, false);
		return success;
	}
	else
#endif
	{
		RwFrame* frame = m_pPed->m_apFrames[PED_HEAD]->m_pFrame;
		RwMatrix* frameMat = RwFrameGetMatrix(frame);

		if (!(m_pPed->m_apFrames[PED_HEAD]->m_nFlags & IGNORE_ROTATION)) {
			m_pPed->m_apFrames[PED_HEAD]->m_nFlags |= IGNORE_ROTATION;
			ExtractYawAndPitchLocal(frameMat, &m_sHead.m_fYaw, &m_sHead.m_fPitch);
		}

		RwMatrix* worldMat = RwMatrixCreate();
		worldMat = GetWorldMatrix(RwFrameGetParent(frame), worldMat);

		ExtractYawAndPitchWorld(worldMat, &yaw, &pitch);
		RwMatrixDestroy(worldMat);

		yaw += m_sTorso.m_fYaw;
		float neededYawTurn = CGeneral::LimitRadianAngle(targetYaw - yaw);
		pitch *= Cos(neededYawTurn);

		float neededPitchTurn = CGeneral::LimitRadianAngle(targetPitch - pitch);
		eLimbMoveStatus headStatus = (eLimbMoveStatus)MoveLimb(m_sHead, neededYawTurn, neededPitchTurn, ms_headInfo);
		if (headStatus == ANGLES_SET_TO_MAX)
			success = false;

		if (headStatus != ANGLES_SET_EXACTLY && !bLookaroundHeadOnly) {
			float remainingTurn = CGeneral::LimitRadianAngle(targetYaw - m_pPed->m_fHeadingCurrent);
			if (MoveLimb(m_sTorso, remainingTurn, targetPitch, ms_torsoInfo))
				success = true;
		}
		CMatrix nextFrame = CMatrix(frameMat, false);
		CVector framePos = nextFrame.GetPosition();

		nextFrame.SetRotateZ(m_sHead.m_fPitch);
		nextFrame.RotateX(m_sHead.m_fYaw);
		nextFrame.GetPosition() += framePos;
		nextFrame.UpdateRW();

		if (!bLookaroundHeadOnly)
			RotateTorso(m_pPed->m_apFrames[PED_TORSO], &m_sTorso, false);

	}
	return success;
}

bool
CPedIKPS::RestoreLookAt(void)
{
	bool result = false;
	float yaw, pitch;

#ifdef PED_SKIN
	if(IsClumpSkinned(m_pPed->m_pRwClump)){
		if (m_pPed->m_apFrames[PED_HEAD]->m_nFlags & IGNORE_ROTATION) {
			m_pPed->m_apFrames[PED_HEAD]->m_nFlags &= (~IGNORE_ROTATION);
		} else {
			ExtractYawAndPitchLocalSkinned(m_pPed->m_apFrames[PED_HEAD], &yaw, &pitch);
			if (MoveLimb(m_sHead, yaw, pitch, ms_headRestoreInfo) == ANGLES_SET_EXACTLY)
				result = true;
		}
		RotateHead();
	}else
#endif
	{
		RwMatrix *mat = RwFrameGetMatrix(m_pPed->m_apFrames[PED_HEAD]->m_pFrame);
		if (m_pPed->m_apFrames[PED_HEAD]->m_nFlags & IGNORE_ROTATION) {
			m_pPed->m_apFrames[PED_HEAD]->m_nFlags &= (~IGNORE_ROTATION);
		} else {
			ExtractYawAndPitchLocal(mat, &yaw, &pitch);
			if (MoveLimb(m_sHead, yaw, pitch, ms_headRestoreInfo) == ANGLES_SET_EXACTLY)
				result = true;
		}

		CMatrix matrix(mat, false);
		CVector pos = matrix.GetPosition();
		matrix.SetRotateZ(m_sHead.m_fPitch);
		matrix.RotateX(m_sHead.m_fYaw);
		matrix.Translate(pos.x, pos.y, pos.z);
		matrix.UpdateRW();
	}
	if (!bLookaroundHeadOnly){
		MoveLimb(m_sTorso, 0.0f, 0.0f, ms_torsoInfo);
		if (!bLookaroundHeadOnly)
			RotateTorso(m_pPed->m_apFrames[PED_TORSO], &m_sTorso, false);
	}
	return result;
}

void
CPedIKPS::RotateTorso(AnimBlendFrameData *node, LimbOrientation *limb, bool changeRoll)
{
#ifdef PED_SKIN
	if(IsClumpSkinned(m_pPed->m_pRwClump)){
		RtQuat *q = &node->m_pAnimFrame->q;
#ifndef FIX_BUGS
		// this is what the game does (also VC), but it does not look great
		RtQuatRotatePS(q, &XaxisIK, RADTODEG(limb->m_fYaw), rwCOMBINEPRECONCAT);
		RtQuatRotatePS(q, &ZaxisIK, RADTODEG(limb->m_fPitch), rwCOMBINEPRECONCAT);	// pitch
#else
		// copied the code from the non-skinned case
		// this seems to work ok

		// We can't get the parent matrix of an hanim frame but
		// this function is always called with PED_MID, so we know the parent frame.
		// Trouble is that PED_MID is "Smid" on PS2/PC but BONE_torso on mobile/xbox...
		// Assuming BONE_torso, the parent is BONE_mid, so let's use that:
		RwMatrix *mat = GetBoneMatrix(m_pPed, BONE_Smid);

		RwV3d vec1, vec2;
		vec1.x = mat->right.z;
		vec1.y = mat->up.z;
		vec1.z = mat->at.z;
		float c = Cos(m_pPed->m_fHeadingCurrent);
		float s = Sin(m_pPed->m_fHeadingCurrent);
		vec2.x = -(c*mat->right.x + s*mat->right.y);
		vec2.y = -(c*mat->up.x + s*mat->up.y);
		vec2.z = -(c*mat->at.x + s*mat->at.y);

		// Not sure what exactly to do here
		RtQuatRotatePS(q, &vec1, RADTODEG(limb->m_fYaw), rwCOMBINEPRECONCAT);
		RtQuatRotatePS(q, &vec2, RADTODEG(limb->m_fPitch), rwCOMBINEPRECONCAT);
#endif
		m_pPed->bDontAcceptIKLookAts = true;
	}else
#endif
	{
		RwFrame *f = node->m_pFrame;
		RwMatrix *mat = GetWorldMatrix(RwFrameGetParent(f), RwMatrixCreate());

		RwV3d upVector = { mat->right.z, mat->up.z, mat->at.z };
		RwV3d rightVector;
		RwV3d pos = RwFrameGetMatrix(f)->pos;

		// rotation == 0 -> looking in y direction
		// left? vector
		float c = Cos(m_pPed->m_fHeadingCurrent);
		float s = Sin(m_pPed->m_fHeadingCurrent);
		rightVector.x = -(c*mat->right.x + s*mat->right.y);
		rightVector.y = -(c*mat->up.x + s*mat->up.y);
		rightVector.z = -(c*mat->at.x + s*mat->at.y);

		if(changeRoll){
			// Used when aiming only involves over the legs.(canAimWithArm)
			// Automatically changes roll(forward rotation) axis of the parts above upper legs while moving, based on position of upper legs.
			// Not noticeable in normal conditions...

			RwV3d forwardVector;
			CVector inversedForward = CVector::Cross(CVector(0.0f, 0.0f, 1.0f), mat->up);
			inversedForward.Normalize();
			float dotProduct = CVector::Dot(mat->at, inversedForward);
			if(dotProduct > 1.0f) dotProduct = 1.0f;
			if(dotProduct < -1.0f) dotProduct = -1.0f;
			float alpha = Acos(dotProduct);

			if(mat->at.z < 0.0f)
				alpha = -alpha;

			forwardVector.x = s * mat->right.x - c * mat->right.y;
			forwardVector.y = s * mat->up.x - c * mat->up.y;
			forwardVector.z = s * mat->at.x - c * mat->at.y;

			float curYaw, curPitch;
			ExtractYawAndPitchWorld(mat, &curYaw, &curPitch);
			RwMatrixRotate(RwFrameGetMatrix(f), &rightVector, RADTODEG(limb->m_fPitch), rwCOMBINEPOSTCONCAT);
			RwMatrixRotate(RwFrameGetMatrix(f), &upVector, RADTODEG(limb->m_fYaw - (curYaw - m_pPed->m_fHeadingCurrent)), rwCOMBINEPOSTCONCAT);
			RwMatrixRotate(RwFrameGetMatrix(f), &forwardVector, RADTODEG(alpha), rwCOMBINEPOSTCONCAT);
		}else{
			// pitch
			RwMatrixRotate(RwFrameGetMatrix(f), &rightVector, RADTODEG(limb->m_fPitch), rwCOMBINEPOSTCONCAT);
			// yaw
			RwMatrixRotate(RwFrameGetMatrix(f), &upVector, RADTODEG(limb->m_fYaw), rwCOMBINEPOSTCONCAT);
		}
		RwFrameGetMatrix(f)->pos = pos;
		RwMatrixDestroy(mat);
	}
}

RwFrame*
GetFirstFrameCallbackPS(RwFrame* child, void* data)
{
	*(RwFrame**)data = child;
	return nil;
}

RwFrame*
GetFirstChildPS(RwFrame *frame)
{
	RwFrame *child;

	child = nil;
	RwFrameForAllChildren(frame, GetFirstFrameCallbackPS, &child);
	return child;
}

bool
CPedIKPS::PointGunInDirectionUsingArm(float targetYaw, float targetPitch)
{
	bool result = false;

	RwV3d upVector;	// only for non-skinned
	RwMatrix *matrix;
	float yaw, pitch;
#ifdef PED_SKIN
	if(IsClumpSkinned(m_pPed->m_pRwClump)){
		matrix = RwMatrixCreate();
		*matrix = *GetComponentMatrix(m_pPed, PED_UPPERARMR/*PED_HEAD*/);
		ExtractYawAndPitchWorld(matrix, &yaw, &pitch);
		RwMatrixDestroy(matrix);
	}else
#endif
	{
		RwFrame *frame = m_pPed->m_apFrames[PED_UPPERARMR]->m_pFrame;
		matrix = GetWorldMatrix(RwFrameGetParent(frame), RwMatrixCreate());

		// with PED_SKIN this is actually done below (with a memory leak)
		upVector.x = matrix->right.z;
		upVector.y = matrix->up.z;
		upVector.z = matrix->at.z;

		ExtractYawAndPitchWorld(matrix, &yaw, &pitch);
		RwMatrixDestroy(matrix);
	}

	RwV3d rightVector = { 0.0f, 0.0f, 1.0f };
	RwV3d forwardVector = { 1.0f, 0.0f, 0.0f };

	float uaYaw, uaPitch;
#ifdef PED_SKIN
	if(IsClumpSkinned(m_pPed->m_pRwClump)){
		uaYaw = targetYaw;
		uaPitch = targetPitch + DEGTORAD(10.0f);
	}else
#endif
	{
		uaYaw = targetYaw - m_sTorso.m_fYaw - DEGTORAD(15.0f);
		uaPitch = CGeneral::LimitRadianAngle(targetPitch - pitch);
	}
	eLimbMoveStatus uaStatus = (eLimbMoveStatus)MoveLimb(m_sUpperArm, uaYaw, uaPitch, ms_upperArmInfo);
	if (uaStatus == ANGLES_SET_EXACTLY) {
		bGunPointedSuccessfully = true;
		result = true;
	}

#ifdef PED_SKIN
	// this code is completely missing on xbox & android, but we can keep it with the check
	if(!IsClumpSkinned(m_pPed->m_pRwClump))
#endif
	if (uaStatus == ANGLES_SET_TO_MAX) {
		float laYaw = uaYaw - m_sUpperArm.m_fYaw;

		eLimbMoveStatus laStatus;
		if (laYaw > 0.0f)
			laStatus = (eLimbMoveStatus)MoveLimb(m_sLowerArm, laYaw, -DEGTORAD(45.0f), ms_lowerArmInfo);
		else
			laStatus = (eLimbMoveStatus)MoveLimb(m_sLowerArm, laYaw, 0.0f, ms_lowerArmInfo);

		if (laStatus == ANGLES_SET_EXACTLY) {
			bGunPointedSuccessfully = true;
			result = true;
		}

#ifdef PED_SKIN // adi: added this
		if (IsClumpSkinned(m_pPed->m_pRwClump))
		{
			RtQuat* q = &m_pPed->m_apFrames[PED_UPPERARMR]->m_pAnimFrame->q;
			RtQuatRotatePS(q, &YaxisIK, RADTODEG(-m_sLowerArm.m_fYaw), rwCOMBINEPOSTCONCAT);
			RtQuatRotatePS(q, &XaxisIK, RADTODEG(m_sLowerArm.m_fPitch), rwCOMBINEPOSTCONCAT);
			m_pPed->bDontAcceptIKLookAts = true;
		}
		else
#endif // PED_SKIN
		{
			RwFrame* child = GetFirstChildPS(m_pPed->m_apFrames[PED_UPPERARMR]->m_pFrame);
			RwV3d pos = RwFrameGetMatrix(child)->pos;
			RwMatrixRotate(RwFrameGetMatrix(child), &forwardVector, RADTODEG(m_sLowerArm.m_fPitch), rwCOMBINEPOSTCONCAT);
			RwMatrixRotate(RwFrameGetMatrix(child), &rightVector, RADTODEG(-m_sLowerArm.m_fYaw), rwCOMBINEPOSTCONCAT);
			RwFrameGetMatrix(child)->pos = pos;
		}
	}

#ifdef PED_SKIN
	if(IsClumpSkinned(m_pPed->m_pRwClump)){
		RtQuat *q = &m_pPed->m_apFrames[PED_UPPERARMR]->m_pAnimFrame->q;
		RtQuatRotatePS(q, &XaxisIK, RADTODEG(m_sUpperArm.m_fYaw), rwCOMBINEPOSTCONCAT);
		RtQuatRotatePS(q, &ZaxisIK, RADTODEG(m_sUpperArm.m_fPitch), rwCOMBINEPOSTCONCAT);
		m_pPed->bDontAcceptIKLookAts = true;
	}else
#endif
	{
		RwFrame *frame = m_pPed->m_apFrames[PED_UPPERARMR]->m_pFrame;
		// with PED_SKIN we're also getting upVector here
		RwV3d pos = RwFrameGetMatrix(frame)->pos;
		RwMatrixRotate(RwFrameGetMatrix(frame), &rightVector, RADTODEG(m_sUpperArm.m_fPitch), rwCOMBINEPOSTCONCAT);
		RwMatrixRotate(RwFrameGetMatrix(frame), &upVector, RADTODEG(m_sUpperArm.m_fYaw), rwCOMBINEPOSTCONCAT);
		RwFrameGetMatrix(frame)->pos = pos;
	}
	return result;
}

bool
CPedIKPS::PointGunInDirection(float targetYaw, float targetPitch)
{
	bool result = true;
	bool armPointedToGun = false;
	targetYaw = CGeneral::LimitRadianAngle(targetYaw - m_pPed->GetForward().Heading());
	bGunPointedSuccessfully = false;
	bLookaroundHeadOnly = true;

	if (bAimsWithArm) {
#ifdef FIX_BUGS
		if (!bLC01 && !bStoriesAnims)
			targetPitch *= 0.5f; // adi: too quick with the following fixes
#endif
		armPointedToGun = PointGunInDirectionUsingArm(targetYaw, targetPitch);
#ifdef FIX_BUGS
		if (armPointedToGun && !bLC01 && !bStoriesAnims)
			targetYaw = 0.0f; // adi: just like the broken code
		else
#endif
			targetYaw = CGeneral::LimitRadianAngle(targetYaw - (m_sUpperArm.m_fYaw + m_sLowerArm.m_fYaw));

	}

	// adi: this is totally broken (torso position gets stuck when aiming one handed weapons)
	// note that anims that use arm only work correctly (like stories anims in lc01)
	if (armPointedToGun
#ifdef FIX_BUGS
		&& (bLC01 || bStoriesAnims)
#endif
		) {
		if (bAimsWithArm && m_sTorso.m_fYaw * m_sUpperArm.m_fYaw < 0.0f)
			MoveLimb(m_sTorso, 0.0f, m_sTorso.m_fPitch, ms_torsoInfo);
	}
	else
	{
		// Unused code
		RwMatrix *matrix;
		float yaw, pitch;
#ifdef PED_SKIN
		if(IsClumpSkinned(m_pPed->m_pRwClump)){
			matrix = RwMatrixCreate();
			*matrix = *GetComponentMatrix(m_pPed, PED_UPPERARMR);
			ExtractYawAndPitchWorld(matrix, &yaw, &pitch);
			RwMatrixDestroy(matrix);
		}else
#endif
		{
			matrix = GetWorldMatrix(RwFrameGetParent(m_pPed->m_apFrames[PED_UPPERARMR]->m_pFrame), RwMatrixCreate());
			ExtractYawAndPitchWorld(matrix, &yaw, &pitch);
			RwMatrixDestroy(matrix);
		}
		//

		if (bAimsWithArm) {
			if (targetPitch > 0.0f)
				targetPitch = Max(targetPitch - Abs(targetYaw), 0.0f);
			else
				targetPitch = Min(targetPitch + Abs(targetYaw), 0.0f);
		}
		eLimbMoveStatus status = (eLimbMoveStatus)MoveLimb(m_sTorso, targetYaw, targetPitch, ms_torsoInfo);
		if (status == ANGLES_SET_TO_MAX)
			result = false;
		else if (status == ANGLES_SET_EXACTLY)
			bGunPointedSuccessfully = true;
	}

	if ((CCamEx(TheCamera.m_asCams[TheCamera.m_nActiveCam])).Using3rdPersonMouseCam() && bAimsWithArm)
		RotateTorso(m_pPed->m_apFrames[PED_TORSO], &m_sTorso, true);
	else
		RotateTorso(m_pPed->m_apFrames[PED_TORSO], &m_sTorso, false);

	return result;
}

void
pedikhooks(void)
{
	InjectHook(0x4ED0F0, &CPedIKPS::GetComponentPosition, PATCH_JUMP);
	InjectHook(0x4ED620, &CPedIKPS::LookInDirection, PATCH_JUMP);
	InjectHook(0x4ED810, &CPedIKPS::RestoreLookAt, PATCH_JUMP);
	InjectHook(0x4EDDB0, &CPedIKPS::RotateTorso, PATCH_JUMP);
	InjectHook(0x4ED9B0, &CPedIKPS::PointGunInDirection, PATCH_JUMP);
	InjectHook(0x4EDB20, &CPedIKPS::PointGunInDirectionUsingArm, PATCH_JUMP);

	//MemoryVP::Patch<BYTE>(0x4ED0F0, 0xcc);	// CPedIK::GetComponentPosition		done
	//MemoryVP::Patch<BYTE>(0x4EDDB0, 0xcc);	// CPedIK::RotateTorso			done
	//MemoryVP::Patch<BYTE>(0x4EDD70, 0xcc);	// CPedIK::RestoreGunPosn		no changes
	//MemoryVP::Patch<BYTE>(0x4EDB20, 0xcc);	// CPedIK::PointGunInDirectionUsingArm	done
	//MemoryVP::Patch<BYTE>(0x4ED9B0, 0xcc);	// CPedIK::PointGunInDirection		done
	//MemoryVP::Patch<BYTE>(0x4ED810, 0xcc);	// CPedIK::RestoreLookAt		done
	//MemoryVP::Patch<BYTE>(0x4ED620, 0xcc);	// CPedIK::LookInDirection		done
	//MemoryVP::Patch<BYTE>(0x4ED590, 0xcc);	// CPedIK::LookAtPosition		no changes
}