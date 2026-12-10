//========================================//
// vanguard_zombie.shader
// The zombie tint of the game mode Zombie (vg_mode zombie): cgame
// (src/cgame/cg_vg_zombie.c, CG_VG_Zombie_Tint) draws every model part
// of a zombie a second time with this shader and a pale green in the
// refEntity's colour. Stock assets only: the image is the renderer's
// built-in $whiteimage, no texture is shipped.
//   no depthFunc equal - the rig test (Xvfb, llvmpipe) showed no tint at
//                      all with it; the default depth test (less or
//                      equal) already limits the pass to the model's own
//                      pixels, as the second pass has the same geometry
//                      at the same depth, and a multiply cannot brighten
//                      anything behind it
//   blendFunc filter - GL_DST_COLOR GL_ZERO: the colour multiplies the
//                      lit model, so it darkens and greens it without
//                      hiding the uniform (Axis / Allies stay readable)
//   rgbGen entity    - the colour comes from cgame (shaderRGBA)
//   nopicmip         - a flat white image, nothing to blur
// Switched off by the server cvar vg_mode_zombie_tint 0.
//========================================//

vanguard/zombietint
{
	nopicmip
	{
		map $whiteimage
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen entity
	}
}
