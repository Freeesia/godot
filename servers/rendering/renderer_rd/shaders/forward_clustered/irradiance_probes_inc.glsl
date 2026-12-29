// Irradiance probes provided by the user. See RenderingServer.environment_set_irradiance_probes() for the layout.

const ivec3 IRRADIANCE_PROBE_GRID = ivec3(24, 12, 24);

vec2 irradiance_probe_oct(vec3 n) {
	n /= abs(n.x) + abs(n.y) + abs(n.z);
	vec2 side = vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
	return (n.z >= 0.0 ? n.xy : (1.0 - abs(n.yx)) * side) * 0.5 + 0.5;
}

// Returns the ambient light multiplied by the coverage, and the coverage.
vec4 irradiance_probes_sample(vec3 position, vec3 normal) {
	vec4 result = vec4(0.0);
	float covered = 0.0;
	for (int cascade = 0; cascade < int(irradiance_probes.cascade_count); cascade++) {
		float spacing = irradiance_probes.spacing[cascade];
		vec3 biased = position + normal * 0.3 * spacing;
		// Fade out over the last two probes.
		vec3 edge = vec3(IRRADIANCE_PROBE_GRID / 2 - 1) - abs(biased - irradiance_probes.center) / spacing;
		float inside = clamp(min(edge.x, min(edge.y, edge.z)) * 0.5, 0.0, 1.0);
		float share = inside * (1.0 - result.a);
		if (share <= 0.0) {
			continue;
		}
		ivec3 base = ivec3(floor(biased / spacing));
		vec3 f = biased / spacing - vec3(base);
		vec4 sum = vec4(0.0);
		float known = 0.0;
		float missing = 0.0;
		for (int i = 0; i < 8; i++) {
			ivec3 corner = ivec3(i, i >> 1, i >> 2) & 1;
			ivec3 cell = base + corner;
			ivec3 slot = cell - IRRADIANCE_PROBE_GRID * ivec3(floor(vec3(cell) / vec3(IRRADIANCE_PROBE_GRID)));
			ivec3 lap = (cell - slot) / IRRADIANCE_PROBE_GRID;
			vec2 tile = vec2(slot.xz * 8 + 1);
			const vec2 texel = 1.0 / vec2(IRRADIANCE_PROBE_GRID.xz * 8);
			float layer = float(cascade * IRRADIANCE_PROBE_GRID.y + slot.y);
			vec4 light = textureLod(sampler2DArray(irradiance_probe_irradiance, SAMPLER_LINEAR_CLAMP), vec3((tile + irradiance_probe_oct(normal) * 6.0) * texel, layer), 0.0);
			vec3 weights = mix(1.0 - f, f, vec3(corner));
			float weight = weights.x * weights.y * weights.z + 1e-5;
			// Probes inside geometry are ignored. The share of missing probes is left to the coarser cascades and the sky.
			float id = float(((lap.x & 15) | (lap.z & 15) << 4 | (lap.y & 3) << 8) + 1);
			if (abs(light.a - id) > 0.5) {
				if (abs(light.a + id) > 0.5) {
					missing += weight;
				}
				continue;
			}
			known += weight;
			vec3 probe = vec3(cell) * spacing;
			float facing = dot(normalize(probe - position + 1e-4), normal) * 0.5 + 0.5;
			vec3 ray = biased - probe;
			float range = length(ray);
			vec2 moments = textureLod(sampler2DArray(irradiance_probe_distance, SAMPLER_LINEAR_CLAMP), vec3((tile + irradiance_probe_oct(ray / max(range, 1e-4)) * 6.0) * texel, layer), 0.0).rg;
			float visible = 1.0;
			if (range > moments.x) {
				float variance = abs(moments.y - moments.x * moments.x) + 1e-3;
				float excess = range - moments.x;
				visible = variance / (variance + excess * excess);
				visible = max(visible * visible * visible, 0.02);
			}
			sum += vec4(light.rgb, 1.0) * (weight * (facing * facing + 0.2) * visible);
		}
		if (known == 0.0) {
			continue;
		}
		float gathered = known / (known + missing);
		covered = max(covered, inside * gathered);
		// Blend with the coarser cascade where few probes are visible.
		result += vec4(sum.rgb / sum.a, 1.0) * share * gathered * min(sum.a * 8.0, 1.0);
	}
	// Do not fill in the sky where probes are only hidden.
	return result.a > 0.0 ? result * (covered / result.a) : result;
}
