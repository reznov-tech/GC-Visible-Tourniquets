modded class SCR_CharacterDamageManagerComponent
{
	//------------------------------------------------------------------------------------------------
	override void UpdateCharacterGroupDamage(ECharacterHitZoneGroup hitZoneGroup)
	{
		if (hitZoneGroup != ECharacterHitZoneGroup.LEFTLEG && hitZoneGroup != ECharacterHitZoneGroup.RIGHTLEG)
		{
			super.UpdateCharacterGroupDamage(hitZoneGroup);
			return;
		}

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetOwner());
		SCR_CharacterControllerComponent controller;
		if (character)
			controller = SCR_CharacterControllerComponent.Cast(character.GetCharacterController());

		bool left = GetGroupTourniquetted(ECharacterHitZoneGroup.LEFTLEG);
		bool right = GetGroupTourniquetted(ECharacterHitZoneGroup.RIGHTLEG);
		if (!controller || (!left && !right))
		{
			super.UpdateCharacterGroupDamage(hitZoneGroup);
			if (controller)
				controller.GCVT_SetLegTourniquets(false, false);

			return;
		}

		// Vanilla substitutes a fixed injury for each covered leg. Retain its
		// health calculation for BOTH legs so ACE still sees the real injury.
		float leftDamage = 1 - GetGroupHealthScaled(ECharacterHitZoneGroup.LEFTLEG);
		float rightDamage = 1 - GetGroupHealthScaled(ECharacterHitZoneGroup.RIGHTLEG);
		float injury = (leftDamage + rightDamage) * 0.5 * m_fMovementDamageMultiplier;
		SetMovementDamage(Math.Clamp(injury, 0, m_fMaxMovementDamage));
		controller.GCVT_SetLegTourniquets(left, right);
	}
}
