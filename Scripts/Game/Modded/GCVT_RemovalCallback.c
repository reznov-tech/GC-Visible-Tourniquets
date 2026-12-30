// Do not end treatment on a rejected transfer or on a newly reapplied band.
class GCVT_RemovalCallback : ScriptedInventoryOperationCallback
{
	ChimeraCharacter m_Patient;
	ECharacterHitZoneGroup m_Group;

	//------------------------------------------------------------------------------------------------
	override protected void OnComplete()
	{
		if (!m_Patient)
			return;

		SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(m_Patient.GetDamageManager());
		if (!damage || damage.GetGroupTourniquetted(m_Group))
			return;

		array<ref SCR_PersistentDamageEffect> effects = damage.GetAllPersistentEffectsOfType(SCR_TourniquetDamageEffect);
		foreach (SCR_PersistentDamageEffect effect : effects)
		{
			SCR_HitZone zone = SCR_HitZone.Cast(effect.GetAffectedHitZone());
			if (zone && zone.GetHitZoneGroup() == m_Group)
				damage.TerminateDamageEffect(effect);
		}
	}
}
