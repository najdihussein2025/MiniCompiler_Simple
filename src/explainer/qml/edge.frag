// edge.frag — colour of one arrow.
//   uProgress      draw-in: only the part with vT <= uProgress exists (the cone appears at 1)
//   uDashed        ε-arrows: 8 units of tube, 6 of gap
//   uGlowProgress  the glow (uGlowColor, strength uGlowStrength) covers vT <= uGlowProgress,
//                  with a bright head at the front: light travelling along the arrow
VARYING float vT;
VARYING float vS;

void MAIN()
{
    if (vT > uProgress)
        discard;
    if (uDashed > 0.5 && vT < 0.999 && mod(vS, 14.0) > 8.0)
        discard;

    float lit = vT <= uGlowProgress ? uGlowStrength : 0.0;
    float head = uGlowStrength * (1.0 - smoothstep(0.0, 0.07, abs(vT - uGlowProgress)))
                 * (1.0 - step(0.999, uGlowProgress));
    vec3 colour = mix(uBaseColor.rgb, uGlowColor.rgb, lit);

    BASE_COLOR = vec4(colour, 1.0);
    EMISSIVE_COLOR = uEmissive.rgb * (1.0 - lit) + uGlowColor.rgb * (0.9 * lit + 1.8 * head);
    METALNESS = 0.1;
    ROUGHNESS = 0.35;
}
