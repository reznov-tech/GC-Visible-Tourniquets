modded class SCR_CharacterControllerComponent
{
	protected bool m_bGCVTLeftLeg;
	protected bool m_bGCVTRightLeg;
	protected float m_fGCVTLastLimit = 1;
	protected float m_fGCVTInjury;
	protected bool m_bGCVTStepPending;
	protected static AnimationEventID s_iGCVTLeftDown = -1;
	protected static AnimationEventID s_iGCVTRightDown = -1;

	protected static const float GCVT_SINGLE_LIMIT = 0.70;
	protected static const float GCVT_DOUBLE_LIMIT = 0.44;
	protected static const float GCVT_SINGLE_STEP = 0.28;
	protected static const float GCVT_DOUBLE_STEP = 0.14;

	//------------------------------------------------------------------------------------------------
	void GCVT_SetLegTourniquets(bool left, bool right)
	{
		bool active = left || right;
		SCR_ChimeraCharacter character = GetCharacter();
		if (!character)
			return;

		float injury;
		if (active)
			injury = Math.Clamp(character.GetDamageManager().GetMovementDamage(), 0, 1);

		if (left == m_bGCVTLeftLeg && right == m_bGCVTRightLeg && injury == m_fGCVTInjury)
			return;

		bool wasActive = m_bGCVTLeftLeg || m_bGCVTRightLeg;
		m_bGCVTLeftLeg = left;
		m_bGCVTRightLeg = right;
		m_fGCVTInjury = injury;
		if (m_bGCVTStepPending)
		{
			GetGame().GetCallqueue().Remove(GCVT_EndStep);
			m_bGCVTStepPending = false;
		}

		if (!active)
		{
			GetOnAnimationEvent().Remove(GCVT_FootDown);
			character.SetSpeedLimit(this, 1);
			m_fGCVTLastLimit = 1;
			return;
		}

		if (!wasActive)
		{
			if (s_iGCVTLeftDown == -1)
			{
				s_iGCVTLeftDown = GameAnimationUtils.RegisterAnimationEvent("LFootDown");
				s_iGCVTRightDown = GameAnimationUtils.RegisterAnimationEvent("RFootDown");
			}

			GetOnAnimationEvent().Insert(GCVT_FootDown);
		}

		GCVT_EndStep();
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_FootDown(AnimationEventID eventType, AnimationEventID userString, int param, float start, float end)
	{
		if (!(m_bGCVTLeftLeg && eventType == s_iGCVTLeftDown) && !(m_bGCVTRightLeg && eventType == s_iGCVTRightDown))
			return;

		SCR_ChimeraCharacter character = GetCharacter();
		if (!character || IsDead() || IsUnconscious() || character.GetParent() || GetStance() == ECharacterStance.PRONE)
			return;

		// Only simulate steps on the server and the predicting player.
		if (!Replication.IsServer() && SCR_PlayerController.GetLocalControlledEntity() != character)
			return;

		float movement = GetMovementSpeed();
		if (movement <= 0)
			return;

		float pace = Math.Clamp(movement / 3.0, 1.0 / 3.0, 1);
		float available = Math.Min(1 - m_fGCVTInjury, pace * (1 - m_fGCVTInjury * pace));
		float factor = GCVT_SINGLE_LIMIT - GCVT_SINGLE_STEP;
		if (m_bGCVTLeftLeg && m_bGCVTRightLeg)
			factor = GCVT_DOUBLE_LIMIT - GCVT_DOUBLE_STEP;

		GCVT_ApplyLimit(character, available * factor);
		// One release per loaded footfall, even when movement stops mid-stride.
		if (m_bGCVTStepPending)
			GetGame().GetCallqueue().Remove(GCVT_EndStep);

		m_bGCVTStepPending = true;
		GetGame().GetCallqueue().CallLater(GCVT_EndStep, 150);
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_EndStep()
	{
		m_bGCVTStepPending = false;
		SCR_ChimeraCharacter character = GetCharacter();
		if (!character || (!m_bGCVTLeftLeg && !m_bGCVTRightLeg))
			return;

		float factor = GCVT_SINGLE_LIMIT;
		if (m_bGCVTLeftLeg && m_bGCVTRightLeg)
			factor = GCVT_DOUBLE_LIMIT;

		GCVT_ApplyLimit(character, (1 - m_fGCVTInjury) * factor);
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_ApplyLimit(SCR_ChimeraCharacter character, float limit)
	{
		if (Math.AbsFloat(limit - m_fGCVTLastLimit) < 0.002)
			return;

		m_fGCVTLastLimit = limit;
		character.SetSpeedLimit(this, limit, true);
	}
}
