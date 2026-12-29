# GC Visible Tourniquets

![Combat Application Tourniquet fitted to the upper arm](thumbnail.png)

Check a casualty’s upper arms and thighs for applied tourniquets. Each band follows its limb and disappears when the medic removes the item. The game handles treatment and inventory.

| In-game item | Worn model |
| --- | --- |
| US tourniquet | Olive webbing and buckle |
| Soviet tourniquet | Red rubber band |
| Combat Application Tourniquet (CAT) | Black webbing, a ribbed windlass, a red pull tab and a white TIME strap |

## Using the addon

Load GC Visible Tourniquets with Arma Reforger. The addon uses the base game's four medical slots. It has no required GC or ACE package. Medical overhauls that replace those slots or the character inventory may need a compatibility patch.

The US and Soviet items work with existing loadouts. Mission authors can add the modern CAT using this prefab.

~~~text
{96D976104D774B67}Prefabs/Items/Medicine/Tourniquet_01/GCC_Tourniquet_CAT.et
~~~

The CAT is a separate item. Existing loadouts keep their original tourniquets. This addon leaves damage, bleeding, medical actions and equipment distribution to the game and the other loaded addons.

## Reading the modern CAT

The white strip shows the 24-hour mission time when the item entered the limb slot. For example, a CAT applied at 09:36 keeps that mark when the clock advances, the patient falls or a medic changes the patient's clothing. Removing the item clears the mark. Reapplying it writes a new time. The server records the minute for each item. The digits follow the curved strip on the worn model.

The grey RAT lettering identifies the pull strap. Both thigh buckles face toward the front and inside of the legs. The strap, buckle, rod and tab share one mesh and the same leg attachment.

## Uniform fit

The addon looks at the jacket and trousers independently. A different camouflage using the same wearable model gets the same fit, including when a unit mixes pieces from two sets.

- GC 2020 Russian loadouts include VKPO, field VKPO, Triada, 6Sh122 and the PCU L5 and CCUE combination.
- Other supported models include the MultiCam ACU, FROG, Crye G3, Velocity long sleeve, VKPO with 6B51 pads and Goblin camouflage.
- Clothing addons are optional. The modern US preview shows the GC Army Infantry clothing combination from Tactical Flava on an RHS soldier.

The bands have separate left and right shapes. Tapered edges meet the fabric, with extra clearance over deep cargo pockets. The addon leaves the original clothing mesh and inventory intact. Loose folds or ghillie leaves may still obscure part of a band in some poses. Unrecognized clothing uses the standard fit.

## Development

Open **addon.gproj** in Reforger Tools. The character prefab override contains only the limb attachments. The script selects a worn mesh from the item and garment, then updates the fit for supported unconscious poses. The FBX and TGA sources are included alongside the compiled models and materials.

In a local Workbench test, each of the three types appeared on all four limbs. Removing all four cleared the visible bands and increased the receiving inventory count by four. Custom clothing may fit differently. The local 2020 US test also covered falling, the supine pose and reapplying the same CAT at a different mission time. Dedicated server and join-in-progress behavior remain unverified.

## Credits and license

Developed by reznov-tech from the Global Conflicts Core tourniquet prototype. Uses Arma Reforger medical slots and references base-game items by resource ID. Arma Reforger is a product of Bohemia Interactive. This community addon is distributed under the [Arma Public License Share Alike](LICENSE).
