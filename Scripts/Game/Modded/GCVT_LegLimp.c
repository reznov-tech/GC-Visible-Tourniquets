modded class SCR_CharacterControllerComponent
{
	protected bool m_bGCVTLeftLeg;
	protected bool m_bGCVTRightLeg;
	protected TNodeId m_iGCVTLeftFoot;
	protected TNodeId m_iGCVTRightFoot;
	protected float m_fGCVTLastLimit = 1;

	protected static const float GCVT_SINGLE_LIMIT = 0.70;
	protected static const float GCVT_DOUBLE_LIMIT = 0.44;
	protected static const float GCVT_SINGLE_STEP = 0.28;
	protected static const float GCVT_DOUBLE_STEP = 0.14;

	//------------------------------------------------------------------------------------------------
	void GCVT_SetLegTourniquets(bool left, bool right)
	{
		SCR_ChimeraCharacter character = GetCharacter();
		if (!character)
			return;

		if (!left && !right)
		{
			if (m_bGCVTLeftLeg || m_bGCVTRightLeg)
			{
				character.SetSpeedLimit(this, 1);
				m_fGCVTLastLimit = 1;
			}
		}
		else if (!m_bGCVTLeftLeg && !m_bGCVTRightLeg)
		{
			m_iGCVTLeftFoot = -1;
			m_iGCVTRightFoot = -1;
			if (character.GetAnimation())
			{
				m_iGCVTLeftFoot = character.GetAnimation().GetBoneIndex("LeftFoot");
				m_iGCVTRightFoot = character.GetAnimation().GetBoneIndex("RightFoot");
			}
		}

		m_bGCVTLeftLeg = left;
		m_bGCVTRightLeg = right;
		if (left || right)
			GCVT_UpdateLimp(character);
	}

	//------------------------------------------------------------------------------------------------
	protected override void OnApplyControls(IEntity owner, float timeSlice)
	{
		super.OnApplyControls(owner, timeSlice);
		if (!m_bGCVTLeftLeg && !m_bGCVTRightLeg)
			return;

		SCR_ChimeraCharacter character = GetCharacter();
		if (character && !IsDead() && !IsUnconscious() && !character.GetParent())
			GCVT_UpdateLimp(character);
	}

	//------------------------------------------------------------------------------------------------
	// A raised right foot puts weight on the left leg and vice versa.
	protected float GCVT_GetStepLoad(SCR_ChimeraCharacter character)
	{
		if (m_iGCVTLeftFoot == -1 || m_iGCVTRightFoot == -1 || !character.GetAnimation())
			return 0.4;

		vector left[4], right[4];
		if (!character.GetAnimation().GetBoneMatrix(m_iGCVTLeftFoot, left) || !character.GetAnimation().GetBoneMatrix(m_iGCVTRightFoot, right))
			return 0.4;

		float difference = (right[3][1] - left[3][1]) / 0.085;
		if (m_bGCVTLeftLeg && m_bGCVTRightLeg)
			return Math.Clamp(Math.AbsFloat(difference), 0, 1);

		if (m_bGCVTRightLeg)
			difference = -difference;

		return Math.Clamp(difference, 0, 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_UpdateLimp(SCR_ChimeraCharacter character)
	{
		float movement = GetMovementSpeed();
		float load;
		if (movement > 0 && (GetStance() == ECharacterStance.STAND || GetStance() == ECharacterStance.CROUCH))
			load = GCVT_GetStepLoad(character);

		float factor = GCVT_SINGLE_LIMIT - GCVT_SINGLE_STEP * load;
		if (m_bGCVTLeftLeg && m_bGCVTRightLeg)
			factor = GCVT_DOUBLE_LIMIT - GCVT_DOUBLE_STEP * load;

		// Movement damage and SetSpeedLimit normally compete for the lowest cap.
		// Blend in injury by pace so a slow walk with a fracture still has room
		// for a second limp before reaching the engine's minimum walking speed.
		float injury = Math.Clamp(character.GetDamageManager().GetMovementDamage(), 0, 1);
		float pace = Math.Clamp(movement / 3.0, 1.0 / 3.0, 1);
		float available = Math.Min(1 - injury, pace * (1 - injury * pace));
		float limit = available * factor;
		if (Math.AbsFloat(limit - m_fGCVTLastLimit) < 0.002)
			return;

		m_fGCVTLastLimit = limit;
		character.SetSpeedLimit(this, limit, true);
	}
}
