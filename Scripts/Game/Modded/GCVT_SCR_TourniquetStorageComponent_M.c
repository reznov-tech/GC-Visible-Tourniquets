// Life-state changes are replicated for proxies too. Defer fitting until the pose settles.
modded class SCR_CharacterControllerComponent
{
	override void OnLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState, bool isJIP)
	{
		super.OnLifeStateChanged(previousLifeState, newLifeState, isJIP);
		if (System.IsConsoleApp() || !GetOwner())
			return;

		SCR_TourniquetStorageComponent storage = SCR_TourniquetStorageComponent.Cast(GetOwner().FindComponent(SCR_TourniquetStorageComponent));
		if (storage)
			storage.GCVT_RefreshFit();
	}
}

modded class SCR_TourniquetStorageComponent
{
	protected bool m_bGCVTFitPending;
	GCVT_PreviewComponent m_GCVTPreview;

	//------------------------------------------------------------------------------------------------
	// The limb action is delivered to the server. Only the authority moves an
	// awake patient's item. Never request access to the rest of their gear.
	override bool RemoveTourniquetFromSlot(ECharacterHitZoneGroup eHitZoneGroup, IEntity retrievingCharacter = null)
	{
		ChimeraCharacter patient = ChimeraCharacter.Cast(GetOwner());
		if (!patient || !patient.GetCharacterController())
			return false;

		if (!retrievingCharacter || retrievingCharacter == patient || patient.GetCharacterController().GetLifeState() != ECharacterLifeState.ALIVE)
			return super.RemoveTourniquetFromSlot(eHitZoneGroup, retrievingCharacter);

		if (!Replication.IsServer())
			return false;

		ChimeraCharacter medic = ChimeraCharacter.Cast(retrievingCharacter);
		if (!medic || !medic.GetCharacterController() || medic.GetCharacterController().GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(medic.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory)
			return false;

		for (int i, count = GetSlotsCount(); i < count; i++)
		{
			SCR_TourniquetStorageSlot slot = SCR_TourniquetStorageSlot.Cast(GetSlot(i));
			if (!slot || slot.GetAssociatedHZGroup() != eHitZoneGroup)
				continue;

			IEntity item = Get(i);
			if (!item)
				return false;

			BaseInventoryStorageComponent destination = inventory.FindStorageForItem(item, EStoragePurpose.PURPOSE_DEPOSIT);
			if (!destination)
				return false;

			// Let the receiving storage choose a free slot, independent of limb ID.
			GCVT_RemovalCallback callback = new GCVT_RemovalCallback();
			callback.m_Patient = patient;
			callback.m_Group = eHitZoneGroup;
			return inventory.TryMoveItemToStorage(item, destination, -1, callback);
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void OnAddedToSlot(IEntity item, int slotID)
	{
		super.OnAddedToSlot(item, slotID);

		if (item)
		{
			GCVT_ApplicationTimeComponent tag = GCVT_ApplicationTimeComponent.Cast(item.FindComponent(GCVT_ApplicationTimeComponent));
			if (tag)
				tag.SetApplied(true);
		}

		if (System.IsConsoleApp())
			return;

		GetGame().GetCallqueue().Call(GCVT_ShowTourniquet, item, slotID);
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_ShowTourniquet(IEntity item, int slotID)
	{
		SCR_TourniquetStorageSlot slot = SCR_TourniquetStorageSlot.Cast(GetSlot(slotID));
		if (slot && item && Get(slotID) == item)
		{
			slot.GCVT_Show(item);
			if (m_GCVTPreview)
				m_GCVTPreview.UpdateBand(slotID, slot.GCVT_GetBand());
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnRemovedFromSlot(IEntity item, int slotID)
	{
		super.OnRemovedFromSlot(item, slotID);

		if (item)
		{
			GCVT_ApplicationTimeComponent tag = GCVT_ApplicationTimeComponent.Cast(item.FindComponent(GCVT_ApplicationTimeComponent));
			if (tag)
				tag.SetApplied(false);
		}

		SCR_TourniquetStorageSlot slot = SCR_TourniquetStorageSlot.Cast(GetSlot(slotID));
		if (!slot || System.IsConsoleApp())
			return;

		slot.GCVT_Hide();
		if (m_GCVTPreview)
			m_GCVTPreview.UpdateBand(slotID, null);
	}

	//------------------------------------------------------------------------------------------------
	void GCVT_RefreshFit()
	{
		if (m_bGCVTFitPending)
			return;

		for (int i, count = GetSlotsCount(); i < count; i++)
		{
			if (!Get(i))
				continue;

			// Wait for all loadout changes in this update, then read current occupants.
			m_bGCVTFitPending = true;
			GetGame().GetCallqueue().Call(GCVT_FlushFit);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_FlushFit()
	{
		m_bGCVTFitPending = false;
		if (!GetOwner())
			return;

		for (int i, count = GetSlotsCount(); i < count; i++)
		{
			IEntity item = Get(i);
			if (item)
				GCVT_ShowTourniquet(item, i);
		}
	}

	//------------------------------------------------------------------------------------------------
	void GCVT_RefreshStamp(IEntity item, int minute)
	{
		for (int i, count = GetSlotsCount(); i < count; i++)
		{
			if (Get(i) != item)
				continue;

			SCR_TourniquetStorageSlot slot = SCR_TourniquetStorageSlot.Cast(GetSlot(i));
			if (slot)
			{
				slot.GCVT_UpdateStamp(item, minute);
				if (m_GCVTPreview)
					m_GCVTPreview.UpdateBand(i, slot.GCVT_GetBand());
			}

			return;
		}
	}
}

modded class SCR_TourniquetStorageSlot
{
	protected IEntity m_GCVTBand;
	protected ref GCVT_PullStrap m_GCVTPull;
	protected ResourceName m_GCVTBandModel;
	protected SCR_CharacterControllerComponent m_GCVTController;
	protected IEntity m_GCVTTourniquet;
	protected bool m_bGCVTDown;
	protected bool m_bGCVTRifleFit;
	protected bool m_bGCVTSleeve;
	protected static AnimationEventID s_iGCVTTransitionOut = -1;
	protected string m_sGCVTWornMesh;
	protected string m_sGCVTGarment;
	protected bool m_bGCVTInkNear;
	protected int m_iGCVTStamp = -1;
	protected ref array<IEntity> m_aGCVTInk;

	protected SCR_CompartmentAccessComponent m_GCVTArmAccess;
	protected vector m_vGCVTArmOrigin;

	protected static const ResourceName GCVT_MARKS[10] = {
		"{F53A79E047F69F3E}Assets/Items/GC_Tourniquet/GCVT_Ink_0.xob",
		"{82301168B354704E}Assets/Items/GC_Tourniquet/GCVT_Ink_1.xob",
		"{1B2EA8F1AEB341DE}Assets/Items/GC_Tourniquet/GCVT_Ink_2.xob",
		"{6C24C0795A11AEAE}Assets/Items/GC_Tourniquet/GCVT_Ink_3.xob",
		"{6BE33A283C97146D}Assets/Items/GC_Tourniquet/GCVT_Ink_4.xob",
		"{1CE952A0C835FB1D}Assets/Items/GC_Tourniquet/GCVT_Ink_5.xob",
		"{85F7EB39D5D2CA8D}Assets/Items/GC_Tourniquet/GCVT_Ink_6.xob",
		"{F2FD83B1217025FD}Assets/Items/GC_Tourniquet/GCVT_Ink_7.xob",
		"{8A781F9B18DFBF0B}Assets/Items/GC_Tourniquet/GCVT_Ink_8.xob",
		"{FD727713EC7D507B}Assets/Items/GC_Tourniquet/GCVT_Ink_9.xob"
	};

	//------------------------------------------------------------------------------------------------
	IEntity GCVT_GetBand()
	{
		return m_GCVTBand;
	}

	// Prone transitions change sleeve fit even when the weapon stays equipped.
	protected void GCVT_StanceEvent(AnimationEventID eventType, AnimationEventID userString, int param, float start, float end)
	{
		if (eventType == s_iGCVTTransitionOut)
			GCVT_RefreshPose();
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_WeaponChanged(BaseWeaponComponent weapon)
	{
		GCVT_RefreshPose();
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_RefreshPose()
	{
		if (m_bGCVTSleeve && m_GCVTController && m_GCVTBand)
			GCVT_FitRifleSleeve(GetAssociatedHZGroup());
	}

	//------------------------------------------------------------------------------------------------
	// Only the webbing around the sleeve changes. Keep the bone transform, pull hinge and ink on the same entity.
	protected void GCVT_FitRifleSleeve(ECharacterHitZoneGroup group)
	{
		bool useRifle;
		ECharacterStance stance = m_GCVTController.GetStance();
		bool upright = stance == ECharacterStance.STAND || stance == ECharacterStance.CROUCH;
		if (upright && !m_GCVTController.IsUnconscious() && !m_GCVTController.GetOwner().GetParent())
		{
			BaseWeaponManagerComponent weapons = m_GCVTController.GetWeaponManagerComponent();
			if (weapons && weapons.GetCurrentWeapon())
				useRifle = weapons.GetCurrentWeapon().GetWeaponType() == EWeaponType.WT_RIFLE;
		}

		if (useRifle == m_bGCVTRifleFit)
			return;

		ResourceName model = m_GCVTBandModel;
		if (useRifle && group == ECharacterHitZoneGroup.LEFTARM)
			model = "{6B4982A5D761A32F}Assets/Items/GC_Tourniquet/GCC_Arm_ACU_Rifle_L.xob";
		else if (useRifle)
			model = "{6B4982A5D761A330}Assets/Items/GC_Tourniquet/GCC_Arm_ACU_Rifle_R.xob";

		Resource resource = Resource.Load(model);
		if (!resource || !resource.IsValid())
			return;

		m_GCVTBand.SetObject(resource.GetResource().ToVObject(), "");
		m_GCVTBand.Update();
		m_bGCVTRifleFit = useRifle;
	}

	//------------------------------------------------------------------------------------------------
	// Match the worn garment rather than the faction. British Forces is optional.
	protected string GCVT_GetGarment(IEntity owner, bool arm, out string mesh)
	{
		mesh = string.Empty;
		SCR_CharacterInventoryStorageComponent storage = SCR_CharacterInventoryStorageComponent.Cast(owner.FindComponent(SCR_CharacterInventoryStorageComponent));
		if (!storage)
			return string.Empty;

		IEntity clothing;
		if (arm)
			clothing = storage.GetClothFromArea(LoadoutJacketArea);
		else
			clothing = storage.GetClothFromArea(LoadoutPantsArea);

		if (!clothing || !clothing.GetPrefabData())
			return string.Empty;

		VObject visual = clothing.GetVObject();
		if (visual)
		{
			ResourceName wornModel = visual.GetResourceName();
			mesh = wornModel.GetPath();
		}

		return clothing.GetPrefabData().GetPrefabName();
	}

	//------------------------------------------------------------------------------------------------
	// Model paths are shared by different camouflages and factions. Inspect the worn object
	// so reskins inherit the fit without loading optional clothing addons.
	protected float GCVT_GetFieldScale(string mesh)
	{
		switch (mesh)
		{
			case "Assets/Characters/Uniforms/Jacket_M70/Jacket_M70_01.xob":
				return 1.018;

			case "Assets/Characters/Uniforms/Pants_M70/Pants_M70_01.xob":
				return 1.022;

			case "Assets/Characters/Uniforms/Jacket_Raincoat_01/Jacket_Raincoat_01.xob":
				return 1.093;

			case "Assets/Characters/Uniforms/Pants_Fisherman_01/Pants_Fisherman_01.xob":
				return 1.062;

			case "Assets/Characters/Uniforms/Shirt_CottonShirt_01/Shirt_CottonShirt_01_tucked_deflated.xob":
				return 0.913;

			case "Assets/Characters/Uniforms/Jacket_Denim_01/Jacket_Denim_01.xob":
				return 0.882;

			case "Assets/Characters/Uniforms/ACU_jacket/ACU_jacket.xob":
			case "Assets/Characters/Uniforms/ACU_pants/ACU_pants.xob":
				return 1;

			case "Assets/Characters/Uniforms/6Sh122_Jacket/6sh122_jacket.xob":
				return 0.973;

			case "Assets/Characters/Uniforms/Jacket_VKPO/rhs_triada_combat_shirt.xob":
			case "Assets/Characters/Jackets/Jacket_FROG/Jacket_FROG.xob":
			case "Assets/Characters/Uniforms/Crye_shirt/crye_shirt.xob":
				return 0.935;

			case "Assets/Characters/Uniforms/Jacket_PCU_L5/PCU_L5_deflated.xob":
			case "Assets/Characters/Uniforms/Shirt_Velocity/V_Shirt_longsleeve_AR.xob":
				return 0.92;

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_pants_vkpo.xob":
				return 1.012;

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_pants_6b51_vkpo.xob":
				return 0.981;

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_field_pants_vkpo.xob":
				return 1;

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_triada_combat_pants.xob":
			case "Assets/Characters/Uniforms/Crye_pants/crye_g3_pants.xob":
				return 0.935;

			case "Assets/Characters/Uniforms/Pants_CCUE/CAF_CCUE_T.xob":
			case "Assets/Characters/Uniforms/6Sh122_Pants/6sh122_pants.xob":
				return 0.947;

			case "Assets/Characters/Pants/Pants_FROG/Pants_FROG.xob":
				return 1;

			case "Assets/Characters/Uniforms/Goblin_jacket/Goblin_jacket.xob":
			case "Assets/Characters/Uniforms/Goblin_pants/Goblin_pants.xob":
				return 1.027;

			case "Assets/Characters/Uniforms/Jacket_VKPO/rhs_jacket_vkpo_deflated.xob":
				return 1.014;

			case "Assets/Characters/Uniforms/Jacket_VKPO/rhs_field_jacket_vkpo.xob":
				return 1.057;
		}

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	// Offsets are in the corrected slot frame, in metres. The two sides have different pocket positions.
	protected vector GCVT_PocketOffset(string mesh, bool left, out bool cargo)
	{
		cargo = false;
		switch (mesh)
		{
			case "Assets/Characters/Uniforms/Jacket_Denim_01/Jacket_Denim_01.xob":
			case "Assets/Characters/Uniforms/Shirt_CottonShirt_01/Shirt_CottonShirt_01_tucked_deflated.xob":
				if (left)
					return "-0.007 0 0";
				return "-0.003 0 -0.003";

			case "Assets/Characters/Uniforms/Jacket_Raincoat_01/Jacket_Raincoat_01.xob":
				if (left)
					return "-0.007 0 0";
				return "0.001 0 -0.007";

			case "Assets/Characters/Uniforms/Jacket_M70/Jacket_M70_01.xob":
				if (left)
					return "-0.005 0 0";
				return "0.005 0 0.004";

			case "Assets/Characters/Uniforms/Pants_Fisherman_01/Pants_Fisherman_01.xob":
				cargo = true;
				if (left)
					return "-0.018 0 0.016";
				return "-0.016 0 -0.005";

			case "Assets/Characters/Uniforms/Pants_M70/Pants_M70_01.xob":
				cargo = true;
				if (left)
					return "-0.011 0 -0.003";
				return "-0.003 0 0.002";

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_pants_vkpo.xob":
				cargo = true;
				if (left)
					return "-0.012 0 0.006";
				return "-0.004 0 -0.004";

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_pants_6b51_vkpo.xob":
				cargo = true;
				if (left)
					return "-0.008 0 -0.005";
				return "-0.007 0 -0.001";

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_field_pants_vkpo.xob":
				cargo = true;
				if (left)
					return "0.001 0 0.002";
				return "0.003 0 -0.003";

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_triada_combat_pants.xob":
				if (left)
					return "0 0 0";
				return "0.005 0 0.005";

			case "Assets/Characters/Pants/Pants_FROG/Pants_FROG.xob":
				cargo = true;
				if (left)
					return "0.001 0 -0.001";
				return "0.004 0 -0.003";

			case "Assets/Characters/Uniforms/Jacket_VKPO/rhs_jacket_vkpo_deflated.xob":
				if (left)
					return "0 0 0";
				return "0.003 0 -0.002";

			case "Assets/Characters/Uniforms/Jacket_VKPO/rhs_field_jacket_vkpo.xob":
				if (left)
					return "0 0 0";
				return "0.005 0 -0.003";

			case "Assets/Characters/Uniforms/ACU_jacket/ACU_jacket.xob":
				if (left)
					return "0 0 0";
				return "0.006 0 0.009";
		}

		return vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName GCVT_FieldBand(BaseContainer prefab, bool arm, bool left, bool cargo)
	{
		if (SCR_BaseContainerTools.IsKindOf(prefab, "{96D976104D774B67}Prefabs/Items/Medicine/Tourniquet_01/GCC_Tourniquet_CAT.et"))
		{
			if (arm && left)
				return "{C6DCCD1F474378A7}Assets/Items/GC_Tourniquet/GCC_Arm_ACU_L.xob";
			if (arm)
				return "{37D7F54B341C4D4B}Assets/Items/GC_Tourniquet/GCC_Arm_ACU_R.xob";
			if (cargo && left)
				return "{14C1034A15CE4CB4}Assets/Items/GC_Tourniquet/GCC_Thigh_ACU_Cargo_L.xob";
			if (cargo)
				return "{C56161CAEC96497E}Assets/Items/GC_Tourniquet/GCC_Thigh_ACU_Cargo_R.xob";
			if (left)
				return "{EB6FFAD97C4927A2}Assets/Items/GC_Tourniquet/GCC_Thigh_ACU_L.xob";
			return "{1A64C28D0F16124E}Assets/Items/GC_Tourniquet/GCC_Thigh_ACU_R.xob";
		}

		if (SCR_BaseContainerTools.IsKindOf(prefab, "{FEF9FA4072013B5B}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_USSR_01_base.et"))
		{
			if (arm && left)
				return "{8986930FE6AF4E42}Assets/Items/GC_Tourniquet/GCC_USSR_Arm_ACU_L.xob";
			if (arm)
				return "{C41F8ADF5AC44A35}Assets/Items/GC_Tourniquet/GCC_USSR_Arm_ACU_R.xob";
			if (cargo && left)
				return "{EDB79A38F2234F82}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh_ACU_Cargo_L.xob";
			if (cargo)
				return "{20B528BE59E24325}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh_ACU_Cargo_R.xob";
			if (left)
				return "{3D295950370D4F2B}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh_ACU_L.xob";
			return "{093A14FEDD49487C}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh_ACU_R.xob";
		}

		if (arm && left)
			return "{2996B96BBE524D65}Assets/Items/GC_Tourniquet/GCC_US_Arm_ACU_L.xob";
		if (arm)
			return "{4C2E9876AA344349}Assets/Items/GC_Tourniquet/GCC_US_Arm_ACU_R.xob";
		if (cargo && left)
			return "{E460F071102A4E65}Assets/Items/GC_Tourniquet/GCC_US_Thigh_ACU_Cargo_L.xob";
		if (cargo)
			return "{A4AB94686E6441B4}Assets/Items/GC_Tourniquet/GCC_US_Thigh_ACU_Cargo_R.xob";
		if (left)
			return "{DB15C5ED81774CD8}Assets/Items/GC_Tourniquet/GCC_US_Thigh_ACU_L.xob";
		return "{42815D3EF83E4B67}Assets/Items/GC_Tourniquet/GCC_US_Thigh_ACU_R.xob";
	}

	//------------------------------------------------------------------------------------------------
	// Fit the rubber wrap to the worn mesh. The two limb frames have opposite
	// fore-aft directions, and the sleeve and pocket shapes are asymmetric.
	protected void GCVT_FitSovietWrap(string mesh, bool left, inout vector transform[4])
	{
		switch (mesh)
		{
			case "Assets/Characters/Uniforms/Jacket_Suit_01/Jacket_Suit_01_Brown.xob":
			case "Assets/Characters/Uniforms/Jacket_Suit_01/Jacket_Suit_01.xob":
				if (left)
					GCVT_SeatWrap(transform, "0.001 0 -0.004", 1, 0.94);
				else
					GCVT_SeatWrap(transform, "0 0 0.003", 1, 0.95);
				break;

			case "Assets/Characters/Uniforms/Pants_Suit_01/Pants_Suit_01.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.004 0 -0.004", 0.997, 0.951);
				else
					GCVT_SeatWrap(transform, "0 0 0.004", 0.99, 0.93);
				break;

			case "Assets/Characters/Uniforms/Shirt_CottonShirt_01/Shirt_CottonShirt_01_tucked_deflated.xob":
				if (left)
					GCVT_SeatWrap(transform, "0.001 0 -0.003", 1, 0.944);
				else
					GCVT_SeatWrap(transform, "0 0 0.003", 1, 0.95);
				break;

			case "Assets/Characters/Uniforms/Pants_Trousers_01/Pants_Trousers_01.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.003 0 -0.006", 0.99, 0.917);
				else
					GCVT_SeatWrap(transform, "-0.001 0 0.004", 0.99, 0.915);
				break;

			case "Assets/Characters/Uniforms/Jacket_Raincoat_01/Jacket_Raincoat_01.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.003 0 0.001", 1, 0.94, -0.05);
				else
					GCVT_SeatWrap(transform, "-0.002 0 -0.001", 0.97, 0.916, 0.04);
				break;

			case "Assets/Characters/Uniforms/Pants_Fisherman_01/Pants_Fisherman_01.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.013 0 -0.005", 0.998, 0.943, -0.15);
				else
					GCVT_SeatWrap(transform, "-0.009 0 0.001", 0.959, 0.902, 0.088);
				break;

			case "Assets/Characters/Uniforms/Jacket_Denim_01/Jacket_Denim_01.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.002 0 0.005", 1.027, 0.953, -0.09);
				else
					GCVT_SeatWrap(transform, "-0.001 0 0.002", 1, 0.951, 0.038);
				break;

			case "Assets/Characters/Uniforms/Shirt_Turtleneck_01/Shirt_Turtleneck_01_Deflated.xob":
				if (left)
					GCVT_SeatWrap(transform, "0 0 -0.001", 1, 0.91);
				else
					GCVT_SeatWrap(transform, "0 0 -0.001", 1, 0.993);
				break;

			case "Assets/Characters/Uniforms/Shirt_Turtleneck_01/Shirt_Turtleneck_01.xob":
				if (left)
					GCVT_SeatWrap(transform, "0 0 -0.002", 0.99, 0.903);
				else
					GCVT_SeatWrap(transform, "0 0 -0.001", 1, 1.02);
				break;

			case "Assets/Characters/Uniforms/ACU_jacket/ACU_jacket.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.008 0 -0.002", 1.027, 0.925, -0.141);
				else
					GCVT_SeatWrap(transform, "-0.003 0 0.002", 1, 0.94, 0.048);
				break;

			case "Assets/Characters/Uniforms/ACU_pants/ACU_pants.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.006 0 -0.004", 1.023, 0.949, -0.046);
				else
					GCVT_SeatWrap(transform, "-0.004 0 0.004", 1, 0.935, 0.031);
				break;

			case "Assets/Characters/Uniforms/Jacket_PCU_L5/PCU_L5_deflated.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.004 0 0", 1, 0.971, -0.071);
				else
					GCVT_SeatWrap(transform, "0 0 0.001", 1, 0.948);
				break;

			case "Assets/Characters/Uniforms/Pants_CCUE/CAF_CCUE_T.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.01 0 0.004", 0.997, 0.987, -0.08);
				else
					GCVT_SeatWrap(transform, "-0.002 0 0.001", 1, 0.962);
				break;

			case "Assets/Characters/Uniforms/Jacket_VKPO/rhs_triada_combat_shirt.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.004 0 0.002", 1, 0.953, -0.043);
				else
					GCVT_SeatWrap(transform, "0 0 -0.001", 1, 0.976);
				break;

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_triada_combat_pants.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.008 0 0.015", 0.956, 0.99);
				else
					GCVT_SeatWrap(transform, "-0.008 0 -0.003", 0.97, 1.018);
				break;

			case "Assets/Characters/Uniforms/Jacket_VKPO/rhs_jacket_vkpo_deflated.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.002 0 0", 1, 0.982);
				else
					GCVT_SeatWrap(transform, "0 0 0.001", 1, 0.925);
				break;

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_pants_vkpo.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.009 0 -0.008", 0.963, 0.98, -0.033);
				else
					GCVT_SeatWrap(transform, "0.002 0 0.005", 0.911, 0.977);
				break;

			case "Assets/Characters/Uniforms/Jacket_VKPO/rhs_field_jacket_vkpo.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.005 0 0.004", 1.01, 1.012, -0.087);
				else
					GCVT_SeatWrap(transform, "0 0 0.001", 1, 0.973);
				break;

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_field_pants_vkpo.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.007 0 0.01", 0.982, 0.986, -0.051);
				else
					GCVT_SeatWrap(transform, "-0.006 0 0.007", 1, 0.968);
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_SeatWrap(inout vector transform[4], vector offset, float radialScale, float depthScale, float skew = 0)
	{
		transform[3] = transform[3] + transform[0] * offset[0] + transform[2] * offset[2];
		transform[0] = transform[0] * radialScale;
		// The back of a pocket can be shallower than its front. Keep the fasteners on the outer face.
		transform[2] = transform[2] * depthScale + transform[0] * skew;
	}

	//------------------------------------------------------------------------------------------------
	void GCVT_Show(IEntity item)
	{
		IEntity owner = item.GetParent();
		if (!owner || item.GetPivot() == -1)
			return;

		EntityPrefabData data = item.GetPrefabData();
		if (!data)
			return;

		ECharacterHitZoneGroup group = GetAssociatedHZGroup();
		bool arm = group == ECharacterHitZoneGroup.LEFTARM || group == ECharacterHitZoneGroup.RIGHTARM;
		if (!arm && group != ECharacterHitZoneGroup.LEFTLEG && group != ECharacterHitZoneGroup.RIGHTLEG)
			return;

		BaseContainer prefab = data.GetPrefab();
		string mesh;
		string garment = GCVT_GetGarment(owner, arm, mesh);
		if (m_GCVTBand && m_GCVTTourniquet == item && m_sGCVTWornMesh == mesh && m_sGCVTGarment == garment &&
			(arm || !m_GCVTController || m_GCVTController.IsUnconscious() == m_bGCVTDown))
		{
			if (m_bGCVTSleeve && m_GCVTController && m_GCVTController.IsUnconscious() != m_bGCVTDown)
			{
				m_bGCVTDown = m_GCVTController.IsUnconscious();
				GCVT_RefreshPose();
			}

			return;
		}

		bool soviet = SCR_BaseContainerTools.IsKindOf(prefab, "{FEF9FA4072013B5B}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_USSR_01_base.et");
		bool m88Jacket = arm && (mesh == "Assets/Characters/Uniforms/Jacket_M88/Jacket_M88_01_Deflated.xob" || mesh == "Assets/Characters/Uniforms/Jacket_M88/Jacket_M88_01.xob" || garment.EndsWith("/Jacket_M88.et"));
		bool m88Pants = !arm && (mesh == "Assets/Characters/Uniforms/Pants_M88/Pants_M88_01.xob" || garment.EndsWith("/Pants_M88.et"));
		bool suit = mesh == "Assets/Characters/Uniforms/Jacket_Suit_01/Jacket_Suit_01.xob" || mesh == "Assets/Characters/Uniforms/Pants_Suit_01/Pants_Suit_01.xob";
		if (soviet && mesh == "Assets/Characters/Uniforms/Jacket_Suit_01/Jacket_Suit_01_Brown.xob")
			suit = true;

		bool trousers = mesh == "Assets/Characters/Uniforms/Pants_Trousers_01/Pants_Trousers_01.xob";
		float fittedScale = 1;
		float fieldScale = GCVT_GetFieldScale(mesh);
		// The rubber model has its own M88 moulds. Use the tapered sleeve and thigh for webbing.
		if (!soviet && m88Jacket)
			fieldScale = 0.976;
		else if (!soviet && m88Pants)
			fieldScale = 0.96;
		else if (trousers && group == ECharacterHitZoneGroup.LEFTLEG)
		{
			suit = true;
			fittedScale = 0.995;
		}
		else if (trousers)
			fittedScale = 1.036;
		else if (mesh == "Assets/Characters/Uniforms/Shirt_Turtleneck_01/Shirt_Turtleneck_01_Deflated.xob")
			fittedScale = 0.977;
		bool cargo;
		vector pocket;
		if (fieldScale > 0)
			pocket = GCVT_PocketOffset(mesh, group == ECharacterHitZoneGroup.LEFTLEG || group == ECharacterHitZoneGroup.LEFTARM, cargo);

		ResourceName model;
		if (fieldScale > 0)
			model = GCVT_FieldBand(prefab, arm, group == ECharacterHitZoneGroup.LEFTARM || group == ECharacterHitZoneGroup.LEFTLEG, cargo);
		else if (SCR_BaseContainerTools.IsKindOf(prefab, "{96D976104D774B67}Prefabs/Items/Medicine/Tourniquet_01/GCC_Tourniquet_CAT.et"))
		{
			if (suit && arm)
				model = "{EA611F1B93110CAA}Assets/Items/GC_Tourniquet/GCC_Arm_Suit.xob";
			else if (suit && group == ECharacterHitZoneGroup.RIGHTLEG)
				model = "{66C50E9E054D2674}Assets/Items/GC_Tourniquet/GCC_Thigh_Suit_R.xob";
			else if (suit)
				model = "{5C037E7DD7DDC37D}Assets/Items/GC_Tourniquet/GCC_Thigh_Suit.xob";
			else if (arm)
				model = "{F28DAF74A7890ABE}Assets/Items/GC_Tourniquet/GCC_Arm.xob";
			else if (group == ECharacterHitZoneGroup.RIGHTLEG)
				model = "{6F7742BC419EB356}Assets/Items/GC_Tourniquet/GCC_Thigh_R.xob";
			else
				model = "{6E45C456989D0BD8}Assets/Items/GC_Tourniquet/GCC_Thigh.xob";
		}
		else if (soviet)
		{
			if (suit && arm)
				model = "{90DF5575AD8850A3}Assets/Items/GC_Tourniquet/GCC_USSR_Arm_Suit.xob";
			else if (suit)
				model = "{E3E870C3A72A74E6}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh_Suit.xob";
			else if (m88Jacket)
				model = "{A137A6C7A9C04581}Assets/Items/GC_Tourniquet/GCC_USSR_Arm_M88.xob";
			else if (m88Pants)
				model = "{7A806CE7944B4EA5}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh_M88.xob";
			else if (arm)
				model = "{276C33CEAC6DDC83}Assets/Items/GC_Tourniquet/GCC_USSR_Arm.xob";
			else
				model = "{C9675F2D055B35CB}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh.xob";
		}
		else
		{
			if (suit && arm)
				model = "{F35E3FE16F483835}Assets/Items/GC_Tourniquet/GCC_US_Arm_Suit.xob";
			else if (suit)
				model = "{2579779721C30D88}Assets/Items/GC_Tourniquet/GCC_US_Thigh_Suit.xob";
			else if (arm)
				model = "{E82C8E6B1AE626AF}Assets/Items/GC_Tourniquet/GCC_US_Arm.xob";
			else if (garment.EndsWith("/Trousers_Combat_68Pat_DPM_01.et"))
				model = "{6E52D7C89F964E66}Assets/Items/GC_Tourniquet/GCC_US_Thigh_DPM.xob";
			else
				model = "{BFEF44CC0302ACD5}Assets/Items/GC_Tourniquet/GCC_US_Thigh.xob";
		}

		// The cargo pockets distort differently on the bent and straight legs.
		bool m88 = model == "{7A806CE7944B4EA5}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh_M88.xob";
		bool dpm = model == "{6E52D7C89F964E66}Assets/Items/GC_Tourniquet/GCC_US_Thigh_DPM.xob";
		SCR_CharacterControllerComponent controller;
		bool acuSleeve = arm && mesh == "Assets/Characters/Uniforms/ACU_jacket/ACU_jacket.xob" &&
			(model == "{37D7F54B341C4D4B}Assets/Items/GC_Tourniquet/GCC_Arm_ACU_R.xob" ||
			model == "{C6DCCD1F474378A7}Assets/Items/GC_Tourniquet/GCC_Arm_ACU_L.xob");
		if (m88 || dpm || acuSleeve)
			controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));

		if (controller && !acuSleeve && controller.IsUnconscious())
		{
			bool left = group == ECharacterHitZoneGroup.LEFTLEG;
			if (m88 && left)
				model = "{36C4F5539AA86098}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh_M88_DownL.xob";
			else if (m88)
				model = "{C99F93FC80669E73}Assets/Items/GC_Tourniquet/GCC_USSR_Thigh_M88_DownR.xob";
			else if (left)
				model = "{61A3BEFC805F1BD9}Assets/Items/GC_Tourniquet/GCC_US_Thigh_DPM_DownL.xob";
			else
				model = "{477BFF1883FAC4D8}Assets/Items/GC_Tourniquet/GCC_US_Thigh_DPM_DownR.xob";
		}

		int stamp = -1;
		GCVT_ApplicationTimeComponent tag = GCVT_ApplicationTimeComponent.Cast(item.FindComponent(GCVT_ApplicationTimeComponent));
		if (tag)
			stamp = tag.GetAppliedMinute();


		Resource resource = Resource.Load(model);
		if (!resource || !resource.IsValid())
			return;

		// Use the equipment slot's bone and transform. Inventory hides the actual item.
		vector transform[4];
		item.GetLocalTransform(transform);

		// Left limb bones point down. Roll around the buckle axis to keep TIME upright.
		if (group == ECharacterHitZoneGroup.LEFTARM || group == ECharacterHitZoneGroup.LEFTLEG)
		{
			transform[1] = -transform[1];
			transform[2] = -transform[2];
		}

		// Centre each M88 pocket in the bone frame used by its fitted ring.
		if (m88 && group == ECharacterHitZoneGroup.RIGHTLEG)
		{
			if (controller && controller.IsUnconscious())
				transform[3] = transform[3] + transform[2] * 0.012 - transform[0] * 0.008;
			else
				transform[3] = transform[3] + transform[2] * 0.006 - transform[0] * 0.002;
		}
		else if (m88 && (!controller || !controller.IsUnconscious()))
			transform[3] = transform[3] + transform[2] * 0.005 - transform[0] * 0.008;

		// The suit trouser crease falls farther inboard on the straight leg.
		if (suit && group == ECharacterHitZoneGroup.LEFTLEG)
			transform[3] = transform[3] - transform[2] * 0.006 - transform[0] * 0.010;
		else if (trousers && group == ECharacterHitZoneGroup.RIGHTLEG)
			transform[3] = transform[3] - transform[2] * 0.003 - transform[0] * 0.005;
		else if (suit && group == ECharacterHitZoneGroup.RIGHTLEG)
			transform[3] = transform[3] + transform[2] * 0.003 - transform[0] * 0.003;

		if (fieldScale > 0)
			transform[3] = transform[3] + transform[0] * pocket[0] + transform[2] * pocket[2];

		// Scale around the attachment point, keeping the strap and hardware together.
		if (fieldScale <= 0)
			fieldScale = fittedScale;

		if (fieldScale != 1)
		{
			transform[0] = transform[0] * fieldScale;
			transform[1] = transform[1] * fieldScale;
			transform[2] = transform[2] * fieldScale;
		}

		if (soviet)
			GCVT_FitSovietWrap(mesh, group == ECharacterHitZoneGroup.LEFTARM || group == ECharacterHitZoneGroup.LEFTLEG, transform);

		GCVT_Hide();
		m_sGCVTWornMesh = mesh;
		m_sGCVTGarment = garment;
		m_GCVTTourniquet = item;
		m_GCVTBandModel = model;
		m_GCVTBand = GetGame().SpawnEntity(GenericEntity, owner.GetWorld());
		if (!m_GCVTBand)
			return;

		if (controller)
		{
			m_GCVTController = controller;
			m_bGCVTDown = controller.IsUnconscious();
		}

		m_GCVTBand.SetObject(resource.GetResource().ToVObject(), "");
		owner.AddChild(m_GCVTBand, item.GetPivot());
		m_GCVTBand.SetLocalTransform(transform);
		m_GCVTBand.SetFlags(EntityFlags.VISIBLE);
		m_GCVTBand.Update();
		m_iGCVTStamp = stamp;
		GCVT_AttachCATDetails(group);

		if (acuSleeve && controller)
		{
			m_bGCVTSleeve = true;
			if (s_iGCVTTransitionOut == -1)
				s_iGCVTTransitionOut = GameAnimationUtils.RegisterAnimationEvent("TransitionOut");

			controller.GetOnAnimationEvent().Insert(GCVT_StanceEvent);
			BaseWeaponManagerComponent weapons = controller.GetWeaponManagerComponent();
			if (weapons)
				weapons.m_OnWeaponChangeCompleteInvoker.Insert(GCVT_WeaponChanged);

			GCVT_FitRifleSleeve(group);
			m_GCVTArmAccess = SCR_CompartmentAccessComponent.Cast(owner.FindComponent(SCR_CompartmentAccessComponent));
			if (m_GCVTArmAccess)
			{
				m_vGCVTArmOrigin = transform[3];
				m_GCVTArmAccess.GetOnCompartmentEntered().Insert(GCVT_EnterCompartment);
				m_GCVTArmAccess.GetOnCompartmentLeft().Insert(GCVT_LeaveCompartment);
				GCVT_FitCarriedArm(owner.GetParent());
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_EnterCompartment(IEntity target, BaseCompartmentManagerComponent manager, int mgrID, int slotID, bool move)
	{
		GCVT_FitCarriedArm(target);
		GCVT_RefreshPose();
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_LeaveCompartment(IEntity target, BaseCompartmentManagerComponent manager, int mgrID, int slotID, bool move)
	{
		GCVT_FitCarriedArm(null);
		GCVT_RefreshPose();
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_FitCarriedArm(IEntity target)
	{
		if (!m_GCVTBand)
			return;

		vector fit[4];
		m_GCVTBand.GetLocalTransform(fit);
		// Always use the original bone-local position, including after repeated lifts.
		vector origin = m_vGCVTArmOrigin;
		if (GetAssociatedHZGroup() == ECharacterHitZoneGroup.RIGHTARM && target && target.GetPrefabData() && target.GetPrefabData().GetPrefabName().EndsWith("/ACE_Carrying_CarriedHelperCompartment.et"))
			origin = origin - fit[0] * 0.008 - fit[2] * 0.0115;

		if (fit[3] == origin)
			return;

		fit[3] = origin;
		m_GCVTBand.SetLocalTransform(fit);
		m_GCVTBand.Update();
	}

	//------------------------------------------------------------------------------------------------
	// Each CAT's keeper and pull crease share the same fitted band radius.
	// Other tourniquets have neither detail and return zero.
	protected float GCVT_GetCATRadius(ResourceName model)
	{
		switch (model.GetPath())
		{
			case "Assets/Items/GC_Tourniquet/GCC_Arm.xob": return 0.0625;
			case "Assets/Items/GC_Tourniquet/GCC_Arm_Suit.xob": return 0.065;
			case "Assets/Items/GC_Tourniquet/GCC_Arm_ACU_L.xob": return 0.0868;
			case "Assets/Items/GC_Tourniquet/GCC_Arm_ACU_R.xob": return 0.0908;
			case "Assets/Items/GC_Tourniquet/GCC_Thigh.xob": return 0.108;
			case "Assets/Items/GC_Tourniquet/GCC_Thigh_R.xob": return 0.114;
			case "Assets/Items/GC_Tourniquet/GCC_Thigh_Suit.xob": return 0.110;
			case "Assets/Items/GC_Tourniquet/GCC_Thigh_Suit_R.xob": return 0.118;
			case "Assets/Items/GC_Tourniquet/GCC_Thigh_ACU_L.xob": return 0.138;
			case "Assets/Items/GC_Tourniquet/GCC_Thigh_ACU_R.xob": return 0.128;
			case "Assets/Items/GC_Tourniquet/GCC_Thigh_ACU_Cargo_L.xob": return 0.143;
			case "Assets/Items/GC_Tourniquet/GCC_Thigh_ACU_Cargo_R.xob": return 0.144;
		}

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_AttachCATDetails(ECharacterHitZoneGroup group)
	{
		float radius = GCVT_GetCATRadius(m_GCVTBandModel);
		if (radius <= 0)
			return;

		float angle;
		if (group == ECharacterHitZoneGroup.LEFTLEG)
			angle = -62 * Math.DEG2RAD;
		else if (group == ECharacterHitZoneGroup.RIGHTLEG)
			angle = 83 * Math.DEG2RAD;

		m_GCVTPull = new GCVT_PullStrap();
		m_GCVTPull.Attach(m_GCVTBand, radius, angle, this);
	}

	//------------------------------------------------------------------------------------------------
	void GCVT_UpdateStamp(IEntity item, int minute)
	{
		if (m_GCVTTourniquet != item || m_iGCVTStamp == minute)
			return;

		m_iGCVTStamp = minute;
		GCVT_ClearInk();
		if (m_bGCVTInkNear && m_GCVTPull)
			m_GCVTPull.ShowInk();
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_ClearInk()
	{
		if (m_aGCVTInk)
		{
			foreach (IEntity mark : m_aGCVTInk)
			{
				if (mark)
					delete mark;
			}

			m_aGCVTInk = null;
		}
	}

	//------------------------------------------------------------------------------------------------
	void GCVT_SetInkRange(bool nearby, float radius, float angle)
	{
		m_bGCVTInkNear = nearby;
		if (!nearby)
		{
			GCVT_ClearInk();
			return;
		}

		int stamp = m_iGCVTStamp;
		if (!m_GCVTBand || m_aGCVTInk || stamp < 0)
			return;

		vector normal = Vector(Math.Cos(angle), 0, Math.Sin(angle));
		vector along = Vector(-Math.Sin(angle), 0, Math.Cos(angle));
		int hour = stamp / 60;
		int minute = stamp % 60;
		// HMM or HHMM. Start at the same spot beside TIME, including midnight (000).
		int digits[4] = {hour / 10, hour % 10, minute / 10, minute % 10};
		float positions[4] = {0.00129, -0.00353, -0.00842, -0.01321};
		float offsets[4] = {0.0192, 0.01942, 0.01917, 0.01953};
		int first = 0;
		if (hour < 10)
			first = 1;

		m_aGCVTInk = {};
		for (int i; i < 4 - first; i++)
		{
			Resource resource = Resource.Load(GCVT_MARKS[digits[first + i]]);
			if (!resource || !resource.IsValid())
				continue;

			IEntity mark = GetGame().SpawnEntity(GenericEntity, m_GCVTBand.GetWorld());
			if (!mark)
				continue;

			// Each stroke lies tangent to the 64 mm arc, just above the weave.
			float height = positions[i];
			float width = 1.17;
			if (first == 1)
			{
				height = 0.00056 - 0.0066 * i;
				width = 1.53;
			}
			float tilt = height / 0.064;
			float cosine = Math.Sqrt(1 - tilt * tilt);
			float depth = radius + 0.02768 + 0.064 * (cosine - 1);
			vector local[4];
			// The digits are flat in X. Match their culling radius to the keeper without stretching the writing.
			local[0] = (normal * cosine + vector.Up * tilt) * 6.5;
			local[1] = (vector.Up * cosine - normal * tilt) * width;
			local[2] = along * 1.78;
			local[3] = normal * depth + vector.Up * height + along * offsets[i];
			mark.SetObject(resource.GetResource().ToVObject(), "");
			m_GCVTBand.AddChild(mark, -1);
			mark.SetLocalTransform(local);
			mark.SetFlags(EntityFlags.VISIBLE);
			mark.Update();
			m_aGCVTInk.Insert(mark);
		}
	}

	//------------------------------------------------------------------------------------------------
	void GCVT_Hide()
	{
		if (m_bGCVTSleeve && m_GCVTController)
		{
			m_GCVTController.GetOnAnimationEvent().Remove(GCVT_StanceEvent);
			BaseWeaponManagerComponent weapons = m_GCVTController.GetWeaponManagerComponent();
			if (weapons)
				weapons.m_OnWeaponChangeCompleteInvoker.Remove(GCVT_WeaponChanged);
		}

		m_bGCVTSleeve = false;
		if (m_GCVTArmAccess)
		{
			m_GCVTArmAccess.GetOnCompartmentEntered().Remove(GCVT_EnterCompartment);
			m_GCVTArmAccess.GetOnCompartmentLeft().Remove(GCVT_LeaveCompartment);
			m_GCVTArmAccess = null;
		}

		if (m_GCVTPull)
		{
			m_GCVTPull.Detach();
			m_GCVTPull = null;
		}

		m_iGCVTStamp = -1;
		m_bGCVTInkNear = false;
		GCVT_ClearInk();

		m_bGCVTRifleFit = false;
		m_GCVTController = null;
		m_GCVTTourniquet = null;
		if (m_GCVTBand)
			delete m_GCVTBand;
	}
}

// Equipment can arrive after the medical slots during replication or change during treatment.
modded class SCR_CharacterInventoryStorageComponent
{
	//------------------------------------------------------------------------------------------------
	protected override void OnAddedToSlot(IEntity item, int slotID)
	{
		super.OnAddedToSlot(item, slotID);
		GCVT_RefreshTourniquets(slotID);
	}

	//------------------------------------------------------------------------------------------------
	protected override void OnRemovedFromSlot(IEntity item, int slotID)
	{
		super.OnRemovedFromSlot(item, slotID);
		GCVT_RefreshTourniquets(slotID);
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_RefreshTourniquets(int slotID)
	{
		IEntity owner = GetOwner();
		if (!owner || System.IsConsoleApp())
			return;

		// Include other worn layers that can switch a jacket or trouser mesh.
		if (!LoadoutSlotInfo.Cast(GetSlot(slotID)))
			return;

		SCR_TourniquetStorageComponent storage = SCR_TourniquetStorageComponent.Cast(owner.FindComponent(SCR_TourniquetStorageComponent));
		if (storage)
			storage.GCVT_RefreshFit();
	}
}
