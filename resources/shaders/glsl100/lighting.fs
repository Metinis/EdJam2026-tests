#version 100

#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif

varying vec3 fragPosition;
varying vec2 fragTexCoord;
varying vec4 fragColor;
varying vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

#define SHADOW_BIAS_MIN      0.0003
#define SHADOW_BIAS_SLOPE    0.0015
#define SHADOW_NORMAL_OFFSET 1.5
#define PCF_RADIUS           1
#define PCF_SAMPLES          9.0
#define CASCADE_DEBUG_DIM    0.4
#define CASCADE_DEBUG_TINT   0.15

#define     MAX_LIGHTS              4
#define     LIGHT_DIRECTIONAL       0
#define     LIGHT_POINT             1

struct Light {
    int enabled;
    int type;
    vec3 position;
    vec3 target;
    vec4 color;
};

uniform Light lights[MAX_LIGHTS];
uniform vec4 ambient;
uniform vec3 viewPos;
uniform float fogDensity;
uniform vec3 fogColor;

uniform int shadowsOn;
uniform int shadowDebug;
uniform mat4 lightVP0;
uniform mat4 lightVP1;
uniform mat4 lightVP2;
uniform mat4 lightVP3;
uniform sampler2D shadowMap0;
uniform sampler2D shadowMap1;
uniform sampler2D shadowMap2;
uniform sampler2D shadowMap3;
uniform vec4 cascadeSplits;
uniform vec4 cascadeTexelWorld;
uniform vec3 viewDir;
uniform float shadowTexel;

float shadowTest(sampler2D map, vec2 uv, float z)
{
    return z > texture2D(map, uv).r ? 1.0 : 0.0;
}

float shadowBilinear(sampler2D map, vec2 uv, float z)
{
    vec2 st = uv/shadowTexel - 0.5;
    vec2 f = fract(st);
    vec2 base = (floor(st) + 0.5)*shadowTexel;
    float a = shadowTest(map, base, z);
    float b = shadowTest(map, base + vec2(shadowTexel, 0.0), z);
    float c = shadowTest(map, base + vec2(0.0, shadowTexel), z);
    float d = shadowTest(map, base + vec2(shadowTexel, shadowTexel), z);
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float pcf(sampler2D map, mat4 vp, vec3 pos, float bias)
{
    vec4 lp = vp*vec4(pos, 1.0);
    vec3 c = lp.xyz/lp.w*0.5 + 0.5;
    if (c.x < 0.0 || c.x > 1.0 || c.y < 0.0 || c.y > 1.0 || c.z > 1.0) return 0.0;

    float z = c.z - bias;
    float hits = 0.0;
    for (int x = -PCF_RADIUS; x <= PCF_RADIUS; x++)
    {
        for (int y = -PCF_RADIUS; y <= PCF_RADIUS; y++)
        {
            hits += shadowBilinear(map, c.xy + vec2(float(x), float(y))*shadowTexel, z);
        }
    }
    return hits/PCF_SAMPLES;
}

int cascadeIndex()
{
    float depth = dot(fragPosition - viewPos, viewDir);
    if (depth < cascadeSplits.x) return 0;
    if (depth < cascadeSplits.y) return 1;
    if (depth < cascadeSplits.z) return 2;
    if (depth < cascadeSplits.w) return 3;
    return 4;
}

float shadowFactor(vec3 normal, vec3 light)
{
    if (shadowsOn == 0) return 0.0;

    float slope = 1.0 - max(dot(normal, light), 0.0);
    float bias = SHADOW_BIAS_MIN + SHADOW_BIAS_SLOPE*slope;
    int c = cascadeIndex();
    if (c == 0) return pcf(shadowMap0, lightVP0, fragPosition + normal*cascadeTexelWorld.x*SHADOW_NORMAL_OFFSET, bias);
    if (c == 1) return pcf(shadowMap1, lightVP1, fragPosition + normal*cascadeTexelWorld.y*SHADOW_NORMAL_OFFSET, bias);
    if (c == 2) return pcf(shadowMap2, lightVP2, fragPosition + normal*cascadeTexelWorld.z*SHADOW_NORMAL_OFFSET, bias);
    if (c == 3) return pcf(shadowMap3, lightVP3, fragPosition + normal*cascadeTexelWorld.w*SHADOW_NORMAL_OFFSET, bias);
    return 0.0;
}

vec3 cascadeTint()
{
    int c = cascadeIndex();
    if (c == 0) return vec3(1.0, 0.3, 0.3);
    if (c == 1) return vec3(0.3, 1.0, 0.3);
    if (c == 2) return vec3(0.3, 0.3, 1.0);
    if (c == 3) return vec3(1.0, 1.0, 0.3);
    return vec3(1.0);
}

void main()
{
    vec4 texelColor = texture2D(texture0, fragTexCoord);
    vec3 lightDot = vec3(0.0);
    vec3 normal = normalize(fragNormal);
    vec3 viewD = normalize(viewPos - fragPosition);
    vec3 specular = vec3(0.0);

    vec4 tint = colDiffuse*fragColor;

    for (int i = 0; i < MAX_LIGHTS; i++)
    {
        if (lights[i].enabled == 1)
        {
            vec3 light = vec3(0.0);
            float lit = 1.0;

            if (lights[i].type == LIGHT_DIRECTIONAL)
            {
                light = -normalize(lights[i].target - lights[i].position);
                lit = 1.0 - shadowFactor(normal, light);
            }

            if (lights[i].type == LIGHT_POINT)
            {
                light = normalize(lights[i].position - fragPosition);
            }

            float NdotL = max(dot(normal, light), 0.0);
            lightDot += lights[i].color.rgb*NdotL*lit;

            float specCo = 0.0;
            if (NdotL > 0.0) specCo = pow(max(0.0, dot(viewD, reflect(-(light), normal))), 16.0);
            specular += specCo*lit;
        }
    }

    vec4 finalColor = (texelColor*((tint + vec4(specular, 1.0))*vec4(lightDot, 1.0)));
    finalColor += texelColor*(ambient/10.0)*tint;

    if (shadowDebug == 1 && shadowsOn == 1) finalColor.rgb = finalColor.rgb*CASCADE_DEBUG_DIM + cascadeTint()*CASCADE_DEBUG_TINT;

    gl_FragColor = pow(finalColor, vec4(1.0/2.2));

    float fogDist = length(viewPos - fragPosition);
    float fogAmount = 1.0 - exp(-(fogDensity*fogDist)*(fogDensity*fogDist));
    gl_FragColor.rgb = mix(gl_FragColor.rgb, fogColor, fogAmount);
}
