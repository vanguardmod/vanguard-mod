//========================================//
// vanguard_ads.shader
// Sleeve fade of the fun-mode "aim down sights" (v0.25.0-dev4 sight
// polish). While the sights come up, the first-person weapon's sleeve
// (and the FG42's left hand) is drawn through the twin skins in
// models/vanguard/ads/ with these shaders; src/cgame/cg_vg_ads.c sets
// the entity alpha from 1 (at the hip) down to 0 (at full aim), so the
// sleeve leaves the picture instead of covering a corner of it (the
// Thompson's and the M1 Garand's lower-left blob in the owner's
// screenshots). From the hip nothing changes: the stock skins are used.
//   map              - the stock texture by its stock path: nothing is
//                      copied or changed, the game's own image is drawn
//   rgbGen lightingDiffuse - what the renderer gives a model surface
//                      without a shader script, so the fading sleeve is
//                      lit exactly like the stock one
//   alphaGen entity  - the fade: cgame's refEntity shaderRGBA[3]
//   blendFunc blend  - draws the faded sleeve over what is behind it
//========================================//

vanguard/ads/arm_allied_fade
{
	{
		map models/weapons2/arms/arm_allied.tga
		rgbGen lightingDiffuse
		alphaGen entity
		blendFunc blend
	}
}

vanguard/ads/arm_axis_fade
{
	{
		map models/weapons2/arms/arm_axis.tga
		rgbGen lightingDiffuse
		alphaGen entity
		blendFunc blend
	}
}

// FG42 only: its eye sits in front of the scope mount, where the left
// hand would float below the picture without its sleeve.
vanguard/ads/hand16_fade
{
	{
		map models/weapons2/mp40/hand16.tga
		rgbGen lightingDiffuse
		alphaGen entity
		blendFunc blend
	}
}
