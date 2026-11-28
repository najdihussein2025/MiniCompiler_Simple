// edge.vert — bends the shared arrow template (EdgeMeshGeometry) along one arrow's cubic
// Bézier curve uP0..uP3: a tube of radius uRadius, then a cone of uArrowLength whose tip is
// exactly uP3. Template vertex: x = t along the curve, y = angle around the axis, z = part
// (0 tube, 1 cone side, 2 cone tip, 3 cone base ring, 4 cone base centre).
VARYING float vT;   // where the fragment is along the arrow (0..1), for draw-in and glow
VARYING float vS;   // the same as a distance, for the dashes of ε-arrows

vec3 bezierPoint(float t)
{
    float u = 1.0 - t;
    return uP0 * (u * u * u) + uP1 * (3.0 * u * u * t) + uP2 * (3.0 * u * t * t) + uP3 * (t * t * t);
}

vec3 bezierTangent(float t)
{
    float u = 1.0 - t;
    vec3 d = (uP1 - uP0) * (3.0 * u * u) + (uP2 - uP1) * (6.0 * u * t) + (uP3 - uP2) * (3.0 * t * t);
    if (length(d) < 1e-5)
        d = uP3 - uP0;
    if (length(d) < 1e-5)
        d = vec3(1.0, 0.0, 0.0);
    return normalize(d);
}

// Two unit vectors perpendicular to `axis` (the arrows lie roughly in the x-y plane, so the
// z axis is a stable reference and the tube does not twist).
void frameAround(vec3 axis, out vec3 n, out vec3 b)
{
    vec3 up = abs(axis.z) < 0.9 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    n = normalize(cross(axis, up));
    b = cross(axis, n);
}

void MAIN()
{
    float t = VERTEX.x;
    float angle = VERTEX.y;
    float part = VERTEX.z;

    float chord = length(uP3 - uP0);
    float polygon = length(uP1 - uP0) + length(uP2 - uP1) + length(uP3 - uP2);
    float curveLength = max(0.5 * (chord + polygon), 0.001);
    // The tube stops where the arrowhead begins.
    float tubeEnd = clamp(1.0 - uArrowLength / curveLength, 0.0, 1.0);

    vec3 n;
    vec3 b;
    if (part < 0.5) {
        float tt = t * tubeEnd;
        frameAround(bezierTangent(tt), n, b);
        vec3 out_ = n * cos(angle) + b * sin(angle);
        VERTEX = bezierPoint(tt) + out_ * uRadius;
        NORMAL = out_;
        vT = tt;
        vS = tt * curveLength;
    } else {
        vec3 base = bezierPoint(tubeEnd);
        vec3 axis = uP3 - base;
        axis = length(axis) > 1e-5 ? normalize(axis) : bezierTangent(1.0);
        frameAround(axis, n, b);
        vec3 out_ = n * cos(angle) + b * sin(angle);
        float slope = uArrowRadius / max(uArrowLength, 0.001);
        vec3 sideNormal = normalize(out_ + axis * slope);
        if (part < 1.5) {
            VERTEX = base + out_ * uArrowRadius;
            NORMAL = sideNormal;
        } else if (part < 2.5) {
            VERTEX = uP3;
            NORMAL = sideNormal;
        } else if (part < 3.5) {
            VERTEX = base + out_ * uArrowRadius;
            NORMAL = -axis;
        } else {
            VERTEX = base;
            NORMAL = -axis;
        }
        vT = 1.0;
        vS = curveLength;
    }
}
