# Original voxel art

The approved original 1024px app icon in `assets/icon.png` supplies the main orange ghost. Its exact visible stepped silhouette and side-looking eye pixels were sampled at 27×26 and encoded in `src/native/voxel_art.inc`. No external or generic humanoid character assets are used. The runtime greedily meshes exposed voxel faces and shades true 3D geometry. The hero, inhabitants, animal species and decorative flora have separate original authored pixel/voxel masks. Tree and rock occupancy is independently sculpted in all three dimensions to avoid flat extruded props.

Colors preserve the orange hero and right/left offset eyes; the hero glides, bobs and blinks. The Reef/Space protective frame is an optically subtle depth-tested translucent visor, not a replacement character. Masks are bounded and validated in native tests, including exact white/pupil face area of the approved front art. All artwork remains local.

Eight small original accessory masks sit below the eye pixels, preserve the surrounding orange body and are clipped to the approved solid silhouette. C toggles them session-wide; with accessories disabled the previous native artwork is pixel-identical.
