//========================================//
// vanguard_freezetag.shader
// The ice look of the game mode Freeze Tag (vg_mode freezetag): cgame
// (src/cgame/cg_vg_freezetag.c, CG_VG_FT_Tint) draws every model part
// of a frozen player two more times, with these two shaders and a
// colour in the refEntity. Stock assets only: the image is the
// renderer's built-in $whiteimage, no texture is shipped, and no game
// model is edited.
//
// Only Quake-3-era stages (map, blendFunc, rgbGen entity, alphaGen
// wave, nopicmip), so the stock 2.60b renderer draws them exactly like
// ETLegacy's (the cgame comes from our pk3 and runs on both clients).
// Same rules as vanguard/zombietint (vanguard_zombie.shader):
//   no depthFunc equal - the rig test of the zombie tint (Xvfb,
//                      llvmpipe) showed no tint at all with it; the
//                      default depth test (less or equal) already
//                      limits a pass to the model's own pixels, as it
//                      has the same geometry at the same depth
//   rgbGen entity    - the colour comes from cgame (shaderRGBA)
//   nopicmip         - a flat white image, nothing to blur
// Switched off by the server cvar vg_mode_ft_tint 0.
//========================================//

// The tint: blendFunc filter (GL_DST_COLOR GL_ZERO) multiplies the lit
// model with a pale ice-blue, so it turns cold without hiding the
// uniform (Axis / Allies stay readable; a multiply can never brighten
// anything, so a frozen body does not glow in a dark corner).
vanguard/frozentint
{
	nopicmip
	{
		map $whiteimage
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen entity
	}
}

// The frost shimmer: a faint additive ice-blue that slowly breathes,
// so the ice looks alive and a frozen body reads as frozen (not just
// dark) at a glance. GL_SRC_ALPHA GL_ONE instead of "blendFunc add"
// (GL_ONE GL_ONE): plain add ignores the alpha, and the alpha wave is
// what makes it breathe. Low on purpose (alpha 0.10 .. 0.40 of a dim
// colour, sin wave every 2.5 s): frost, not a glowing model that would
// stand out through the dark like a wallhack hint.
vanguard/frozenshimmer
{
	nopicmip
	{
		map $whiteimage
		blendFunc GL_SRC_ALPHA GL_ONE
		rgbGen entity
		alphaGen wave sin 0.25 0.15 0 0.4
	}
}
