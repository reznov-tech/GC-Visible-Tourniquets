[ComponentEditorProps(category: "GC/Medical", description: "Record mission time when this CAT enters a tourniquet slot.")]
class GCVT_ApplicationTimeComponentClass : ScriptComponentClass
{
}

class GCVT_ApplicationTimeComponent : ScriptComponent
{
	// Minutes since midnight. Zero is a real time, so a packed CAT uses -1.
	[RplProp(onRplName: "OnTimeReceived")]
	protected int m_iAppliedMinute = -1;

	//------------------------------------------------------------------------------------------------
	int GetAppliedMinute()
	{
		return m_iAppliedMinute;
	}

	//------------------------------------------------------------------------------------------------
	void SetApplied(bool applied)
	{
		if (!Replication.IsServer())
			return;

		int stamp = -1;
		if (applied)
		{
			if (m_iAppliedMinute >= 0)
				return;

			ChimeraWorld world = GetOwner().GetWorld();
			TimeAndWeatherManagerEntity clock = world.GetTimeAndWeatherManager();
			if (!clock)
				return;

			int hour, minute, second;
			clock.GetHoursMinutesSeconds(hour, minute, second);
			stamp = (hour % 24) * 60 + minute;
		}

		if (stamp == m_iAppliedMinute)
			return;

		m_iAppliedMinute = stamp;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	// On a proxy the item can enter its slot before the replicated time arrives.
	protected void OnTimeReceived()
	{
		IEntity patient = GetOwner().GetParent();
		if (!patient || System.IsConsoleApp())
			return;

		SCR_TourniquetStorageComponent storage = SCR_TourniquetStorageComponent.Cast(patient.FindComponent(SCR_TourniquetStorageComponent));
		if (storage)
			storage.GCVT_RefreshStamp(GetOwner(), m_iAppliedMinute);
	}
}
