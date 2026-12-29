modded class SCR_TourniquetStorageComponent
{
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
			slot.GCVT_Show(item);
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
	}

	//------------------------------------------------------------------------------------------------
	void GCVT_RefreshFit()
	{
		for (int i, count = GetSlotsCount(); i < count; i++)
		{
			IEntity item = Get(i);
			if (item)
				GetGame().GetCallqueue().Call(GCVT_ShowTourniquet, item, i);
		}
	}
}

modded class SCR_TourniquetStorageSlot
{
	protected IEntity m_GCVTBand;
	protected ResourceName m_GCVTBandModel;
	protected SCR_CharacterControllerComponent m_GCVTController;
	protected IEntity m_GCVTTourniquet;
	protected bool m_bGCVTDown;
	protected string m_sGCVTWornMesh;
	protected int m_iGCVTStamp = -1;
	protected ref array<IEntity> m_aGCVTInk;

	protected static const ResourceName GCVT_MARKS[11] = {
		"{F53A79E047F69F3E}Assets/Items/GC_Tourniquet/GCVT_Ink_0.xob",
		"{82301168B354704E}Assets/Items/GC_Tourniquet/GCVT_Ink_1.xob",
		"{1B2EA8F1AEB341DE}Assets/Items/GC_Tourniquet/GCVT_Ink_2.xob",
		"{6C24C0795A11AEAE}Assets/Items/GC_Tourniquet/GCVT_Ink_3.xob",
		"{6BE33A283C97146D}Assets/Items/GC_Tourniquet/GCVT_Ink_4.xob",
		"{1CE952A0C835FB1D}Assets/Items/GC_Tourniquet/GCVT_Ink_5.xob",
		"{85F7EB39D5D2CA8D}Assets/Items/GC_Tourniquet/GCVT_Ink_6.xob",
		"{F2FD83B1217025FD}Assets/Items/GC_Tourniquet/GCVT_Ink_7.xob",
		"{8A781F9B18DFBF0B}Assets/Items/GC_Tourniquet/GCVT_Ink_8.xob",
		"{FD727713EC7D507B}Assets/Items/GC_Tourniquet/GCVT_Ink_9.xob",
		"{0E7EA17284B40A63}Assets/Items/GC_Tourniquet/GCVT_Ink_10.xob"
	};

	// Check only affected thigh slots. The controller's life-state event can precede the end of the get-up animation.
	protected void GCVT_RefreshPose()
	{
		if (!m_GCVTTourniquet || !m_GCVTController || !m_GCVTBand)
		{
			GCVT_Hide();
			return;
		}

		if (m_GCVTController.IsUnconscious() != m_bGCVTDown)
			GCVT_Show(m_GCVTTourniquet);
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
	// The left and right cargo pockets sit at different depths. Centre the
	// rubber wrap in the limb frame without shortening the hanging end.
	protected void GCVT_FitSovietThigh(string mesh, bool left, inout vector transform[4])
	{
		switch (mesh)
		{
			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_pants_vkpo.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.008 0 -0.003", 0.955, 1.052);
				else
					GCVT_SeatWrap(transform, "0.002 0 0.002", 0.911, 1.018);
				break;

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_field_pants_vkpo.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.008 0 0.011", 0.962, 1.016);
				else
					GCVT_SeatWrap(transform, "-0.004 0 0.001", 1.021, 1.035);
				break;

			case "Assets/Characters/Uniforms/Pants_VKPO/rhs_triada_combat_pants.xob":
				if (left)
					GCVT_SeatWrap(transform, "-0.008 0 0.015", 0.956, 0.99);
				else
					GCVT_SeatWrap(transform, "-0.008 0 -0.003", 0.97, 1.018);
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_SeatWrap(inout vector transform[4], vector offset, float radialScale, float depthScale)
	{
		transform[3] = transform[3] + transform[0] * offset[0] + transform[2] * offset[2];
		transform[0] = transform[0] * radialScale;
		transform[2] = transform[2] * depthScale;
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
		bool soviet = SCR_BaseContainerTools.IsKindOf(prefab, "{FEF9FA4072013B5B}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_USSR_01_base.et");
		bool m88Jacket = arm && (mesh == "Assets/Characters/Uniforms/Jacket_M88/Jacket_M88_01_Deflated.xob" || mesh == "Assets/Characters/Uniforms/Jacket_M88/Jacket_M88_01.xob" || garment.EndsWith("/Jacket_M88.et"));
		bool m88Pants = !arm && (mesh == "Assets/Characters/Uniforms/Pants_M88/Pants_M88_01.xob" || garment.EndsWith("/Pants_M88.et"));
		bool suit = mesh == "Assets/Characters/Uniforms/Jacket_Suit_01/Jacket_Suit_01.xob" || mesh == "Assets/Characters/Uniforms/Pants_Suit_01/Pants_Suit_01.xob";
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
		if (m88 || dpm)
			controller = SCR_CharacterControllerComponent.Cast(owner.FindComponent(SCR_CharacterControllerComponent));

		if (controller && controller.IsUnconscious())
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

		if (m_GCVTBand && model == m_GCVTBandModel && mesh == m_sGCVTWornMesh && stamp == m_iGCVTStamp)
			return;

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

		if (soviet && !arm)
			GCVT_FitSovietThigh(mesh, group == ECharacterHitZoneGroup.LEFTLEG, transform);

		GCVT_Hide();
		m_sGCVTWornMesh = mesh;
		m_GCVTBandModel = model;
		m_GCVTBand = GetGame().SpawnEntity(GenericEntity, owner.GetWorld());
		if (!m_GCVTBand)
			return;

		if (controller)
		{
			m_GCVTController = controller;
			m_GCVTTourniquet = item;
			m_bGCVTDown = controller.IsUnconscious();
			GetGame().GetCallqueue().CallLater(GCVT_RefreshPose, 250, true);
		}

		m_GCVTBand.SetObject(resource.GetResource().ToVObject(), "");
		owner.AddChild(m_GCVTBand, item.GetPivot());
		m_GCVTBand.SetLocalTransform(transform);
		m_GCVTBand.SetFlags(EntityFlags.VISIBLE);
		m_GCVTBand.Update();
		m_iGCVTStamp = stamp;
		if (stamp >= 0)
			GCVT_WriteTime(stamp, group);
	}

	//------------------------------------------------------------------------------------------------
	// The CAT hardware is baked into each fitted band. These offsets locate the white
	// flap in that same mesh space. No world-space tracking or independent physics.
	protected float GCVT_GetInkRadius(ResourceName model)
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
	protected void GCVT_WriteTime(int stamp, ECharacterHitZoneGroup group)
	{
		float radius = GCVT_GetInkRadius(m_GCVTBandModel);
		if (radius <= 0 || stamp < 0)
			return;

		float angle;
		if (group == ECharacterHitZoneGroup.LEFTLEG)
			angle = -62 * Math.DEG2RAD;
		else if (group == ECharacterHitZoneGroup.RIGHTLEG)
			angle = 83 * Math.DEG2RAD;

		vector normal = Vector(Math.Cos(angle), 0, Math.Sin(angle));
		vector along = Vector(-Math.Sin(angle), 0, Math.Cos(angle));
		int hour = stamp / 60;
		int minute = stamp % 60;
		int digits[5] = {hour / 10, hour % 10, 10, minute / 10, minute % 10};
		float positions[5] = {0.00032, -0.00364, -0.00652, -0.00948, -0.01353};
		float offsets[5] = {0.0192, 0.01942, 0.01932, 0.01917, 0.01953};
		m_aGCVTInk = {};
		for (int i; i < 5; i++)
		{
			Resource resource = Resource.Load(GCVT_MARKS[digits[i]]);
			if (!resource || !resource.IsValid())
				continue;

			IEntity mark = GetGame().SpawnEntity(GenericEntity, m_GCVTBand.GetWorld());
			if (!mark)
				continue;

			// Each stroke lies tangent to the 64 mm arc, a tenth of a millimetre above the weave.
			float height = positions[i];
			float tilt = height / 0.064;
			float cosine = Math.Sqrt(1 - tilt * tilt);
			float depth = radius + 0.02746 + 0.064 * (cosine - 1);
			vector local[4];
			local[0] = normal * cosine + vector.Up * tilt;
			local[1] = vector.Up * cosine - normal * tilt;
			local[2] = along;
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
		GetGame().GetCallqueue().Remove(GCVT_RefreshPose);

		m_iGCVTStamp = -1;
		if (m_aGCVTInk)
		{
			foreach (IEntity mark : m_aGCVTInk)
			{
				if (mark)
					delete mark;
			}

			m_aGCVTInk = null;
		}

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
		GCVT_RefreshTourniquets();
	}

	//------------------------------------------------------------------------------------------------
	protected override void OnRemovedFromSlot(IEntity item, int slotID)
	{
		super.OnRemovedFromSlot(item, slotID);
		GCVT_RefreshTourniquets();
	}

	//------------------------------------------------------------------------------------------------
	protected void GCVT_RefreshTourniquets()
	{
		IEntity owner = GetOwner();
		if (!owner || System.IsConsoleApp())
			return;

		SCR_TourniquetStorageComponent storage = SCR_TourniquetStorageComponent.Cast(owner.FindComponent(SCR_TourniquetStorageComponent));
		if (storage)
			storage.GCVT_RefreshFit();
	}
}
