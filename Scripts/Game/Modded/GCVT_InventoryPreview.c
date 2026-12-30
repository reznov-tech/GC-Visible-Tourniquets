// The inventory renderer builds a separate character in its own preview world.
// Bind only while the inventory requests the player's model.
modded class SCR_InventoryMenuUI
{
	override protected void UpdateCharacterPreview()
	{
		GCVT_PreviewComponent.s_Wearer = m_Player;
		super.UpdateCharacterPreview();
		GCVT_PreviewComponent.s_Wearer = null;
	}

	//------------------------------------------------------------------------------------------------
	override void RefreshPlayerWidget()
	{
		if (!m_pInspectedSlot)
			GCVT_PreviewComponent.s_Wearer = m_Player;

		super.RefreshPlayerWidget();
		GCVT_PreviewComponent.s_Wearer = null;
	}
}

class GCVT_PreviewComponentClass : ScriptComponentClass
{
}

class GCVT_PreviewComponent : ScriptComponent
{
	static IEntity s_Wearer;
	protected ref array<IEntity> m_Bands = {};

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		if (!s_Wearer)
			return;

		SCR_TourniquetStorageComponent storage = SCR_TourniquetStorageComponent.Cast(s_Wearer.FindComponent(SCR_TourniquetStorageComponent));
		if (!storage)
			return;

		storage.m_GCVTPreview = this;
		m_Bands.Resize(storage.GetSlotsCount());
		for (int i, count = m_Bands.Count(); i < count; i++)
		{
			SCR_TourniquetStorageSlot slot = SCR_TourniquetStorageSlot.Cast(storage.GetSlot(i));
			if (slot)
				UpdateBand(i, slot.GCVT_GetBand());
		}
	}

	//------------------------------------------------------------------------------------------------
	void UpdateBand(int index, IEntity band)
	{
		if (index < 0 || index >= m_Bands.Count())
			return;

		IEntity previous = m_Bands[index];
		if (previous)
			delete previous;

		if (!band || !GetOwner())
			return;

		IEntity copy = CopyMesh(band, GetOwner());
		m_Bands[index] = copy;
		if (!copy)
			return;

		// Include the CAT pull tab and ink without starting another physics simulation.
		for (IEntity part = band.GetChildren(); part; part = part.GetSibling())
			CopyMesh(part, copy);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity CopyMesh(IEntity source, IEntity parent)
	{
		if (!source.GetVObject())
			return null;

		IEntity copy = GetGame().SpawnEntity(GenericEntity, parent.GetWorld());
		if (!copy)
			return null;

		vector transform[4];
		source.GetLocalTransform(transform);
		copy.SetObject(source.GetVObject(), "");
		parent.AddChild(copy, source.GetPivot());
		copy.SetLocalTransform(transform);
		copy.SetFlags(EntityFlags.VISIBLE);
		copy.Update();
		return copy;
	}
}
