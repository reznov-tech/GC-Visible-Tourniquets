// Cosmetic hinge for the loose end of a worn CAT. All dimensions are in the band's local frame.
class GCVT_PullStrap
{
	protected static const ResourceName PULL = "{6B38FF3E8AD74EAE}Assets/Items/GC_Tourniquet/GCVT_CAT_Pull.xob";
	protected IEntity m_Band;
	protected SCR_TourniquetStorageSlot m_Slot;
	protected float m_fRadius;
	protected float m_fMountAngle;
	protected bool m_bShowInk;
	protected IEntity m_End;
	protected vector m_Out;
	protected vector m_Across;
	protected vector m_Fold;
	protected vector m_LastPosition;
	protected vector m_LastVelocity;
	protected float m_LastTime;
	protected float m_LastStep;
	protected float m_Angle;
	protected float m_Speed;
	protected SCR_CharacterControllerComponent m_Controller;
	protected int m_iQuietSamples;
	protected static AnimationEventID s_iLeftDown = -1;
	protected static AnimationEventID s_iRightDown = -1;

	//------------------------------------------------------------------------------------------------
	void Attach(IEntity band, float radius, float angle, SCR_TourniquetStorageSlot slot)
	{
		m_Band = band;
		m_Slot = slot;
		m_fRadius = radius;
		m_fMountAngle = angle;

		Resource model = Resource.Load(PULL);
		if (model && model.IsValid())
			m_End = GetGame().SpawnEntity(GenericEntity, band.GetWorld());

		// The time must remain readable even if the cosmetic tab failed to load.
		if (!m_End)
		{
			Sample();
			return;
		}

		ChimeraCharacter wearer = ChimeraCharacter.Cast(band.GetParent());
		if (wearer)
			m_Controller = SCR_CharacterControllerComponent.Cast(wearer.GetCharacterController());

		m_Out = Vector(Math.Cos(angle), 0, Math.Sin(angle));
		m_Across = Vector(-Math.Sin(angle), 0, Math.Cos(angle));
		m_Fold = m_Out * (radius + 0.00195) - m_Across * 0.0464 - vector.Up * 0.0304;
		m_End.SetObject(model.GetResource().ToVObject(), "");
		band.AddChild(m_End, -1);
		ApplyFold();
		m_End.SetFlags(EntityFlags.VISIBLE);
		m_End.Update();
		Sample();
	}

	//------------------------------------------------------------------------------------------------
	void Detach()
	{
		GetGame().GetCallqueue().Remove(Sample);
		if (m_Controller && m_iQuietSamples >= 8)
			m_Controller.GetOnAnimationEvent().Remove(OnStep);

		m_Controller = null;
		if (m_End)
			delete m_End;

		m_End = null;
		m_Band = null;
		m_Slot = null;
	}

	//------------------------------------------------------------------------------------------------
	void ShowInk()
	{
		if (m_Slot && m_bShowInk)
			m_Slot.GCVT_SetInkRange(true, m_fRadius, m_fMountAngle);
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyFold()
	{
		// Rotation about the slanted seam keeps both corners fixed. The hinge runs
		// 28.2 mm across the fabric and 17.1 mm up its folded edge.
		float a = 0.8550756;
		float b = 0.5185033;
		vector tangent = vector.Up * a - m_Across * b;
		float s = Math.Sin(m_Angle);
		float c = Math.Cos(m_Angle);
		vector change = tangent * (c - 1.0) - m_Out * s;
		vector local[4];
		local[0] = m_Out * c + tangent * s;
		local[1] = vector.Up + change * a;
		local[2] = m_Across - change * b;
		local[3] = m_Fold;
		m_End.SetLocalTransform(local);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnStep(AnimationEventID eventType, AnimationEventID userString, int param, float start, float end)
	{
		if (eventType != s_iLeftDown && eventType != s_iRightDown)
			return;

		GetGame().GetCallqueue().Remove(Sample);
		Wake();
		Sample();
	}

	//------------------------------------------------------------------------------------------------
	protected void Wake()
	{
		if (m_Controller && m_iQuietSamples >= 8)
			m_Controller.GetOnAnimationEvent().Remove(OnStep);

		m_iQuietSamples = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void Sample()
	{
		if (!m_Band || !m_Slot)
		{
			Wake();
			return;
		}

		// Share the hinge timer. Keep ink through a 12–16 m buffer at the LOD boundary.
		CameraBase camera = GetGame().GetCameraManager().CurrentCamera();
		float distanceSq = 1000000;
		if (camera)
			distanceSq = vector.DistanceSq(camera.GetOrigin(), m_Band.GetOrigin());

		bool show = distanceSq < 144 || (m_bShowInk && distanceSq < 256);
		if (show != m_bShowInk)
		{
			m_bShowInk = show;
			m_Slot.GCVT_SetInkRange(show, m_fRadius, m_fMountAngle);
		}

		if (!m_End || (distanceSq > 169 && m_Angle == 0))
		{
			Wake();
			m_Speed = 0;
			m_LastTime = 0;
			m_LastStep = 0;
			GetGame().GetCallqueue().CallLater(Sample, 500);
			return;
		}

		vector world[4];
		m_Band.GetWorldTransform(world);
		vector anchor = world[3] + world[0] * m_Fold[0] + world[1] * m_Fold[1] + world[2] * m_Fold[2];
		// Keep just the camera range check while resting. A step wakes the hinge
		// immediately. The range check also catches lifts and vehicle motion.
		if (m_iQuietSamples >= 8)
		{
			if (vector.DistanceSq(anchor, m_LastPosition) < 0.0001)
			{
				GetGame().GetCallqueue().CallLater(Sample, 500);
				return;
			}

			Wake();
		}

		float now = m_Band.GetWorld().GetWorldTime();
		float dt = (now - m_LastTime) * 0.001;
		bool nearby = camera && vector.DistanceSq(camera.GetOrigin(), anchor) < 144;
		float previous = m_Angle;
		vector velocity;
		float step;
		// Ignore teleports, long frames, first samples and distance transitions.
		if (!nearby || m_LastTime == 0 || dt > 0.12 || vector.DistanceSq(anchor, m_LastPosition) > 1.0)
		{
			m_Speed = 0;
			m_Angle = 0;
		}
		else if (dt > 0.001)
		{
			velocity = (anchor - m_LastPosition) * (1.0 / dt);
			step = dt;
			// Adjacent velocities were measured at interval midpoints. Warm up for
			// one sample on entering range so a moving vehicle cannot kick the tab.
			vector acceleration;
			if (m_LastStep > 0)
				acceleration = (velocity - m_LastVelocity) * (2.0 / (dt + m_LastStep));
			vector normal = world[0] * m_Out[0] + world[2] * m_Out[2];
			normal.Normalize();
			float drive = Math.Clamp(-vector.Dot(acceleration, normal) * 7.0, -84.0, 84.0);
			// Damped angular spring. Short substeps keep the hinge stable at low frame rates.
			int steps = Math.Ceil(dt / 0.012);
			float h = dt / steps;
			for (int i; i < steps; i++)
			{
				m_Speed += (drive - 324.0 * m_Angle - 16.0 * m_Speed) * h;
				m_Angle += m_Speed * h;
				if (m_Angle < -0.052 || m_Angle > 0.245)
				{
					m_Angle = Math.Clamp(m_Angle, -0.052, 0.245);
					m_Speed = 0;
				}
			}
		}
		// Rest between movements instead of updating the visual for sub-pixel noise.
		if (Math.AbsFloat(m_Angle) < 0.0015 && Math.AbsFloat(m_Speed) < 0.03)
		{
			m_Speed = 0;
			m_Angle = 0;
		}
		m_LastStep = step;
		m_LastVelocity = velocity;
		m_LastPosition = anchor;
		m_LastTime = now;
		if (m_Angle != previous)
		{
			ApplyFold();
			m_End.Update();
		}

		int delay = 25;
		if (!nearby)
			delay = 500;
		else if (m_Controller && m_Angle == 0 && m_Speed == 0 && vector.Dot(velocity, velocity) < 0.01)
		{
			m_iQuietSamples++;
			if (m_iQuietSamples == 8)
			{
				if (s_iLeftDown == -1)
				{
					s_iLeftDown = GameAnimationUtils.RegisterAnimationEvent("LFootDown");
					s_iRightDown = GameAnimationUtils.RegisterAnimationEvent("RFootDown");
				}

				m_Controller.GetOnAnimationEvent().Insert(OnStep);
				delay = 500;
			}
		}
		else
			m_iQuietSamples = 0;

		GetGame().GetCallqueue().CallLater(Sample, delay);
	}
}
