#include "earthwidget.h"

#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QtMath>
#include <cmath>
#include <random>
#include <cstring>

static constexpr float EARTH_RADIUS_KM = 6371.0f;
static constexpr float PI = static_cast<float>(M_PI);

// ─────────────────────────────────────────────────────────────
//  Shader sources
// ─────────────────────────────────────────────────────────────

// ── Earth ──────────────────────────────────────────────────────
static const char *EARTH_VERT = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;

out vec3 vWorldPos;
out vec3 vNormal;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

void main() {
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;
    vNormal   = mat3(transpose(inverse(uModel))) * aNormal;
    gl_Position = uProj * uView * worldPos;
}
)";

static const char *EARTH_FRAG = R"(
#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
out vec4 fragColor;

#define PI 3.14159265358979323846

uniform vec3 uSunDir;
uniform vec3 uViewPos;

// ── Value noise ─────────────────────────────────────────────
float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}
float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f*f*(3.0-2.0*f);
    return mix(mix(hash21(i),           hash21(i+vec2(1,0)), f.x),
               mix(hash21(i+vec2(0,1)), hash21(i+vec2(1,1)), f.x), f.y);
}
float fbm(vec2 p) {
    float v=0.0, a=0.5;
    for(int i=0;i<6;i++){ v+=a*vnoise(p); p=p*2.1+vec2(1.7,9.2); a*=0.5; }
    return v;
}

void main() {
    // Spherical coordinates on the unit sphere
    vec3  n   = normalize(vWorldPos);         // unit sphere position
    float lat = asin(clamp(n.y,-1.0,1.0));   // -π/2 .. π/2
    float lon = atan(n.z, n.x);              // -π .. π
    vec2  uv  = vec2(lon / PI, lat / (PI*0.5)); // -1..1

    // Terrain noise
    float land = fbm(uv * 3.5 + vec2(0.3, 0.7));
    float detail = fbm(uv * 9.0 + vec2(4.1, 2.5));

    // Polar caps (blend in smoothly)
    float absLat  = abs(lat) / (PI * 0.5);   // 0..1
    float iceCap  = smoothstep(0.72, 0.88, absLat);
    float iceEdge = smoothstep(0.65, 0.72, absLat) * (0.4 + 0.6*vnoise(uv*20.0));

    // Land / ocean threshold
    float threshold = 0.50;
    bool  isLand    = (land > threshold) && (iceCap < 0.5);

    vec3 deepOcean   = vec3(0.02, 0.12, 0.38);
    vec3 shallowSea  = vec3(0.04, 0.28, 0.55);
    vec3 tropical    = vec3(0.07, 0.42, 0.65);
    vec3 forest      = vec3(0.10, 0.38, 0.12);
    vec3 grassland   = vec3(0.28, 0.50, 0.18);
    vec3 desert      = vec3(0.62, 0.52, 0.28);
    vec3 mountain    = vec3(0.42, 0.38, 0.32);
    vec3 snowPeak    = vec3(0.88, 0.90, 0.92);
    vec3 iceColor    = vec3(0.88, 0.93, 0.98);

    vec3 baseColor;
    if (!isLand) {
        float depth = clamp((threshold - land) / threshold * 3.0, 0.0, 1.0);
        baseColor = mix(tropical, mix(shallowSea, deepOcean, depth), smoothstep(0.0, 0.4, depth));
    } else {
        float h  = (land - threshold) / (1.0 - threshold);  // 0..1 height
        float d  = detail;
        if (h > 0.6) {
            baseColor = mix(mountain, snowPeak, smoothstep(0.6, 0.9, h));
        } else if (d > 0.58) {
            baseColor = mix(grassland, desert, smoothstep(0.58, 0.80, d));
        } else {
            baseColor = mix(forest, grassland, smoothstep(0.35, 0.58, d));
        }
        // latitude-dependent tinting: tropical belt
        float tropics = 1.0 - smoothstep(0.0, 0.45, absLat);
        baseColor = mix(baseColor, baseColor * vec3(0.95, 1.05, 0.85), tropics * 0.4);
    }

    // Ice caps blend
    baseColor = mix(baseColor, iceColor, iceEdge);
    baseColor = mix(baseColor, iceColor, iceCap);

    // ── Lighting ──────────────────────────────────────────────
    vec3  norm     = normalize(vNormal);
    vec3  sunN     = normalize(uSunDir);
    float diff     = max(dot(norm, sunN), 0.0);
    float ambient  = 0.04;

    // City lights on dark side (faint warm glow over land near coasts)
    float nightFactor = 1.0 - smoothstep(-0.1, 0.15, diff);
    float cityLight   = isLand ? vnoise(uv * 12.0 + vec2(55.0,33.0)) * 0.35 : 0.0;
    vec3  nightColor  = vec3(1.0, 0.85, 0.5) * cityLight * nightFactor;

    // Specular (ocean only)
    float specStr = isLand ? 0.03 : 0.55;
    vec3  viewDir = normalize(uViewPos - vWorldPos);
    vec3  halfV   = normalize(sunN + viewDir);
    float spec    = pow(max(dot(norm, halfV), 0.0), 64.0) * specStr;

    vec3 lit = (ambient + diff * 0.96) * baseColor
               + spec * vec3(1.0, 0.97, 0.90)
               + nightColor;

    // ── Atmosphere rim ────────────────────────────────────────
    float rim    = 1.0 - max(dot(norm, viewDir), 0.0);
    rim          = pow(rim, 4.0);
    float sunRim = max(dot(sunN, viewDir) * 0.5 + 0.5, 0.0);
    vec3  atmRim = mix(vec3(0.20, 0.45, 1.00), vec3(0.80, 0.55, 0.20), sunRim * 0.5);
    lit = mix(lit, atmRim, rim * 0.55 * (diff * 0.5 + 0.5));

    fragColor = vec4(lit, 1.0);
}
)";

// ── Atmosphere glow ────────────────────────────────────────────
static const char *ATM_VERT = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;

out vec3 vNormal;
out vec3 vWorldPos;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vNormal   = mat3(transpose(inverse(uModel))) * aNormal;
    gl_Position = uProj * uView * wp;
}
)";

static const char *ATM_FRAG = R"(
#version 330 core
in vec3 vNormal;
in vec3 vWorldPos;
out vec4 fragColor;

uniform vec3 uSunDir;
uniform vec3 uViewPos;

void main() {
    vec3 norm    = normalize(vNormal);
    vec3 viewDir = normalize(uViewPos - vWorldPos);
    vec3 sunN    = normalize(uSunDir);

    float fresnel   = 1.0 - abs(dot(norm, viewDir));
    fresnel         = pow(fresnel, 2.5);

    float dayFactor = dot(norm, sunN) * 0.5 + 0.5;
    vec3  atmColor  = mix(vec3(0.12, 0.28, 0.85), vec3(0.45, 0.72, 1.0), dayFactor);

    float alpha = fresnel * 0.55 * (0.4 + 0.6 * dayFactor);
    fragColor = vec4(atmColor * alpha, alpha);
}
)";

// ── Satellites ─────────────────────────────────────────────────
static const char *SAT_VERT = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;

out vec3 vColor;

uniform mat4 uView;
uniform mat4 uProj;
uniform float uPointSize;

void main() {
    vColor = aColor;
    vec4 clip = uProj * uView * vec4(aPos, 1.0);
    gl_Position  = clip;
    // perspective-correct point size
    float dist = clip.w;
    gl_PointSize = uPointSize / max(dist * 0.25, 1.0);
}
)";

static const char *SAT_FRAG = R"(
#version 330 core
in  vec3 vColor;
out vec4 fragColor;

void main() {
    vec2  coord = gl_PointCoord - vec2(0.5);
    float d     = length(coord);
    if (d > 0.5) discard;

    // bright core + soft halo
    float core = 1.0 - smoothstep(0.0,  0.18, d);
    float halo = 1.0 - smoothstep(0.18, 0.50, d);
    float alpha = core * 0.95 + halo * 0.45;

    vec3  col = vColor * (core * 1.5 + halo);
    fragColor = vec4(col, alpha);
}
)";

// ── Stars ──────────────────────────────────────────────────────
static const char *STAR_VERT = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in float aBrightness;

out float vBright;

uniform mat4 uView;
uniform mat4 uProj;

void main() {
    vBright = aBrightness;
    // Remove translation from view matrix (skybox trick)
    mat4 view = uView;
    view[3] = vec4(0,0,0,1);
    gl_Position  = uProj * view * vec4(aPos * 500.0, 1.0);
    gl_PointSize = 1.2 + aBrightness * 2.0;
}
)";

static const char *STAR_FRAG = R"(
#version 330 core
in  float vBright;
out vec4  fragColor;

void main() {
    vec2  c = gl_PointCoord - 0.5;
    float d = length(c);
    if (d > 0.5) discard;
    float a = (1.0 - smoothstep(0.0, 0.5, d)) * (0.5 + vBright * 0.5);
    // slight blue-white tint for distant stars
    vec3 col = mix(vec3(0.9, 0.95, 1.0), vec3(1.0, 1.0, 0.95), vBright);
    fragColor = vec4(col, a);
}
)";

// ─────────────────────────────────────────────────────────────
//  Helpers
// ─────────────────────────────────────────────────────────────

// Compute satellite ECI position (Y-up coordinate system)
// i = inclination, Ω = RAAN, u = argument of latitude
static QVector3D satECI(float r, float i, float raan, float u)
{
    float cosU  = cosf(u),  sinU  = sinf(u);
    float cosI  = cosf(i),  sinI  = sinf(i);
    float cosO  = cosf(raan), sinO = sinf(raan);

    float x =  r * (cosO * cosU - sinO * cosI * sinU);
    float y =  r * (sinI * sinU);
    float z =  r * (sinO * cosU + cosO * cosI * sinU);
    return {x, y, z};
}

// ─────────────────────────────────────────────────────────────
//  EarthWidget
// ─────────────────────────────────────────────────────────────

EarthWidget::EarthWidget(QWidget *parent)
    : QOpenGLWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);

    // Define constellation shells (Starlink-like + supplements)
    m_shells = {
        // Shell 0: 72 planes × 22 sats, 53° incl, ~550 km  (main LEO belt)
        { 72, 22, 550.0f, 53.0f,  {1.00f, 0.92f, 0.72f} },
        // Shell 1: 36 planes × 20 sats, 70° incl, ~570 km  (mid-inclination)
        { 36, 20, 570.0f, 70.0f,  {0.72f, 0.88f, 1.00f} },
        // Shell 2: 24 planes × 16 sats, 97.6° incl, ~560 km (sun-synchronous/polar)
        { 24, 16, 560.0f, 97.6f,  {0.72f, 1.00f, 0.82f} },
        // Shell 3: 18 planes × 12 sats, 45° incl, ~1200 km (MEO ring)
        { 18, 12, 1200.0f, 45.0f, {1.00f, 0.70f, 0.55f} },
    };

    connect(&m_frameTimer, &QTimer::timeout, this, [this]{ update(); });
    m_frameTimer.start(16); // ~60 fps
    m_elapsed.start();
}

EarthWidget::~EarthWidget()
{
    makeCurrent();
    m_earthVAO.destroy(); m_earthVBO.destroy(); m_earthEBO.destroy();
    m_atmVAO.destroy();   m_atmVBO.destroy();   m_atmEBO.destroy();
    m_satVAO.destroy();   m_satVBO.destroy();
    m_starVAO.destroy();  m_starVBO.destroy();
    doneCurrent();
}

// ─────────────────────────────────────────────────────────────
//  OpenGL init
// ─────────────────────────────────────────────────────────────

void EarthWidget::initializeGL()
{
    initializeOpenGLFunctions();

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glClearColor(0.0f, 0.0f, 0.02f, 1.0f);

    buildShaders();
    buildEarthGeometry();
    buildStarfield();
    buildSatellites();
}

void EarthWidget::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
    m_proj.setToIdentity();
    m_proj.perspective(45.0f, float(w) / float(h), 0.01f, 1000.0f);
}

// ─────────────────────────────────────────────────────────────
//  Shader builder
// ─────────────────────────────────────────────────────────────

void EarthWidget::buildShaders()
{
    auto compile = [](QOpenGLShaderProgram &prog, const char *v, const char *f) {
        if (!prog.addShaderFromSourceCode(QOpenGLShader::Vertex,   v)) qFatal("vert: %s", prog.log().toUtf8().data());
        if (!prog.addShaderFromSourceCode(QOpenGLShader::Fragment, f)) qFatal("frag: %s", prog.log().toUtf8().data());
        if (!prog.link()) qFatal("link: %s", prog.log().toUtf8().data());
    };
    compile(m_earthProg, EARTH_VERT, EARTH_FRAG);
    compile(m_atmProg,   ATM_VERT,   ATM_FRAG);
    compile(m_satProg,   SAT_VERT,   SAT_FRAG);
    compile(m_starProg,  STAR_VERT,  STAR_FRAG);
}

// ─────────────────────────────────────────────────────────────
//  Geometry: UV sphere
// ─────────────────────────────────────────────────────────────

static void buildUVSphere(int stacks, int slices, float radius,
                          std::vector<float> &verts,
                          std::vector<unsigned int> &idx)
{
    verts.clear(); idx.clear();
    for (int i = 0; i <= stacks; ++i) {
        float phi  = PI * i / stacks - PI * 0.5f;
        float y    = radius * sinf(phi);
        float r    = radius * cosf(phi);
        for (int j = 0; j <= slices; ++j) {
            float theta = 2.0f * PI * j / slices;
            float x = r * cosf(theta);
            float z = r * sinf(theta);
            // pos
            verts.push_back(x); verts.push_back(y); verts.push_back(z);
            // normal (same direction for unit sphere)
            float nx = x / radius, ny = y / radius, nz = z / radius;
            verts.push_back(nx); verts.push_back(ny); verts.push_back(nz);
        }
    }
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            unsigned int a = i * (slices+1) + j;
            unsigned int b = a + slices + 1;
            idx.push_back(a);   idx.push_back(b);   idx.push_back(a+1);
            idx.push_back(b);   idx.push_back(b+1); idx.push_back(a+1);
        }
    }
}

static void setupVAO(QOpenGLFunctions_3_3_Core *gl,
                     QOpenGLVertexArrayObject  &vao,
                     QOpenGLBuffer             &vbo,
                     QOpenGLBuffer             &ebo,
                     const std::vector<float>        &verts,
                     const std::vector<unsigned int> &idx)
{
    vao.create(); vao.bind();
    vbo.create(); vbo.bind();
    vbo.allocate(verts.data(), int(verts.size() * sizeof(float)));
    ebo.create(); ebo.bind();
    ebo.allocate(idx.data(), int(idx.size() * sizeof(unsigned int)));

    // layout 0: position (3f), layout 1: normal (3f)
    gl->glEnableVertexAttribArray(0);
    gl->glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), nullptr);
    gl->glEnableVertexAttribArray(1);
    gl->glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float),
                              reinterpret_cast<void*>(3*sizeof(float)));
    vao.release();
}

void EarthWidget::buildEarthGeometry()
{
    std::vector<float>        verts;
    std::vector<unsigned int> idx;

    // Earth (radius = 1.0, high resolution)
    buildUVSphere(96, 96, 1.0f, verts, idx);
    m_earthIndexCount = int(idx.size());
    setupVAO(this, m_earthVAO, m_earthVBO, m_earthEBO, verts, idx);

    // Atmosphere (radius = 1.028)
    buildUVSphere(48, 48, 1.028f, verts, idx);
    setupVAO(this, m_atmVAO, m_atmVBO, m_atmEBO, verts, idx);
}

// ─────────────────────────────────────────────────────────────
//  Starfield
// ─────────────────────────────────────────────────────────────

void EarthWidget::buildStarfield()
{
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
    std::uniform_real_distribution<float> bright(0.0f, 1.0f);

    const int N = 8000;
    std::vector<float> data; data.reserve(N * 4);

    for (int i = 0; i < N; ++i) {
        // Uniform distribution on sphere
        float x, y, z, len;
        do {
            x = dist(rng); y = dist(rng); z = dist(rng);
            len = sqrtf(x*x + y*y + z*z);
        } while (len < 0.001f || len > 1.0f);
        x /= len; y /= len; z /= len;
        float b = powf(bright(rng), 2.5f);  // bias toward dim stars
        data.push_back(x); data.push_back(y);
        data.push_back(z); data.push_back(b);
    }
    m_starCount = N;

    m_starVAO.create(); m_starVAO.bind();
    m_starVBO.create(); m_starVBO.bind();
    m_starVBO.allocate(data.data(), int(data.size() * sizeof(float)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 4*sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 4*sizeof(float),
                          reinterpret_cast<void*>(3*sizeof(float)));
    m_starVAO.release();
}

// ─────────────────────────────────────────────────────────────
//  Satellite constellation
// ─────────────────────────────────────────────────────────────

void EarthWidget::buildSatellites()
{
    m_satOrbits.clear();

    for (auto &shell : m_shells) {
        float altNorm  = (EARTH_RADIUS_KM + shell.altitudeKm) / EARTH_RADIUS_KM;
        float inclRad  = qDegreesToRadians(shell.inclDeg);

        // Orbital period (s): T = 2π * sqrt(a³/μ), roughly 5400 s at 550 km
        float a_km     = EARTH_RADIUS_KM + shell.altitudeKm;
        float period_s = 2.0f * PI * sqrtf(a_km*a_km*a_km / 398600.4418e9f) *
                         1e4f; // ~5400 s
        float omega    = 2.0f * PI / period_s;  // rad/s real

        for (int p = 0; p < shell.numPlanes; ++p) {
            float raan = 2.0f * PI * p / shell.numPlanes;
            for (int s = 0; s < shell.satsPerPlane; ++s) {
                float phase0 = 2.0f * PI * s / shell.satsPerPlane
                             + PI * p / shell.numPlanes; // stagger planes
                SatData sd;
                sd.radius = altNorm;
                sd.incl   = inclRad;
                sd.raan   = raan;
                sd.phase0 = phase0;
                sd.speed  = omega;
                sd.cr = shell.color.x();
                sd.cg = shell.color.y();
                sd.cb = shell.color.z();
                m_satOrbits.push_back(sd);
            }
        }
    }

    m_satCount = int(m_satOrbits.size());
    m_satPositions.resize(m_satCount);

    // Allocate GPU buffer (positions + color, 6 floats per sat)
    m_satVAO.create(); m_satVAO.bind();
    m_satVBO.create(); m_satVBO.bind();
    m_satVBO.allocate(nullptr, int(m_satCount * 6 * sizeof(float)));

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float),
                          reinterpret_cast<void*>(3*sizeof(float)));
    m_satVAO.release();
}

void EarthWidget::updateSatellitePositions(float timeSec)
{
    // Prepare interleaved [x,y,z, r,g,b] × satCount
    std::vector<float> buf; buf.resize(m_satCount * 6);

    float *ptr = buf.data();
    for (int i = 0; i < m_satCount; ++i) {
        const SatData &sd = m_satOrbits[i];
        float u = sd.phase0 + sd.speed * timeSec * m_timeScale;
        QVector3D pos = satECI(sd.radius, sd.incl, sd.raan, u);
        ptr[0] = pos.x(); ptr[1] = pos.y(); ptr[2] = pos.z();
        ptr[3] = sd.cr;   ptr[4] = sd.cg;   ptr[5] = sd.cb;
        ptr += 6;
    }

    m_satVBO.bind();
    m_satVBO.write(0, buf.data(), int(buf.size() * sizeof(float)));
    m_satVBO.release();
}

// ─────────────────────────────────────────────────────────────
//  Render
// ─────────────────────────────────────────────────────────────

QVector3D EarthWidget::sunDir() const
{
    // Slow sun rotation (~1 revolution per 2 minutes wall-time)
    float t    = m_elapsed.elapsed() / 1000.0f;
    float ang  = t * 0.008f;
    return QVector3D(cosf(ang), 0.25f, sinf(ang)).normalized();
}

void EarthWidget::paintGL()
{
    float t = m_elapsed.elapsed() / 1000.0f;
    updateSatellitePositions(t);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Camera: orbit around Earth
    float yawR   = qDegreesToRadians(m_yaw);
    float pitchR = qDegreesToRadians(m_pitch);
    QVector3D eye(
        m_distance * cosf(pitchR) * sinf(yawR),
        m_distance * sinf(pitchR),
        m_distance * cosf(pitchR) * cosf(yawR)
    );
    QMatrix4x4 view;
    view.lookAt(eye, {0,0,0}, {0,1,0});

    QVector3D sun = sunDir();

    // ── Stars (rendered first, no depth write) ─────────────────
    glDepthMask(GL_FALSE);
    m_starProg.bind();
    m_starProg.setUniformValue("uView", view);
    m_starProg.setUniformValue("uProj", m_proj);
    m_starVAO.bind();
    glDrawArrays(GL_POINTS, 0, m_starCount);
    m_starVAO.release();
    m_starProg.release();
    glDepthMask(GL_TRUE);

    // ── Earth ─────────────────────────────────────────────────
    QMatrix4x4 earthModel; // identity (Earth at origin)
    m_earthProg.bind();
    m_earthProg.setUniformValue("uModel",   earthModel);
    m_earthProg.setUniformValue("uView",    view);
    m_earthProg.setUniformValue("uProj",    m_proj);
    m_earthProg.setUniformValue("uSunDir",  sun);
    m_earthProg.setUniformValue("uViewPos", eye);
    m_earthVAO.bind();
    glDrawElements(GL_TRIANGLES, m_earthIndexCount, GL_UNSIGNED_INT, nullptr);
    m_earthVAO.release();
    m_earthProg.release();

    // ── Atmosphere (additive blend, front-face cull for outer ring) ──
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);  // additive for glow
    m_atmProg.bind();
    m_atmProg.setUniformValue("uModel",   earthModel);
    m_atmProg.setUniformValue("uView",    view);
    m_atmProg.setUniformValue("uProj",    m_proj);
    m_atmProg.setUniformValue("uSunDir",  sun);
    m_atmProg.setUniformValue("uViewPos", eye);
    m_atmVAO.bind();
    glDrawElements(GL_TRIANGLES, m_earthIndexCount, GL_UNSIGNED_INT, nullptr);
    m_atmVAO.release();
    m_atmProg.release();
    glDisable(GL_CULL_FACE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // ── Satellites (additive blend for glow) ───────────────────
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    m_satProg.bind();
    m_satProg.setUniformValue("uView",      view);
    m_satProg.setUniformValue("uProj",      m_proj);
    m_satProg.setUniformValue("uPointSize", 12.0f);
    m_satVAO.bind();
    glDrawArrays(GL_POINTS, 0, m_satCount);
    m_satVAO.release();
    m_satProg.release();
    glDepthMask(GL_TRUE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// ─────────────────────────────────────────────────────────────
//  Input
// ─────────────────────────────────────────────────────────────

void EarthWidget::mousePressEvent(QMouseEvent *e)
{
    m_lastMouse = e->pos();
    m_dragging  = true;
}

void EarthWidget::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_dragging) return;
    QPoint delta = e->pos() - m_lastMouse;
    m_yaw   += delta.x() * 0.4f;
    m_pitch  = qBound(-89.0f, m_pitch - delta.y() * 0.4f, 89.0f);
    m_lastMouse = e->pos();
    update();
}

void EarthWidget::wheelEvent(QWheelEvent *e)
{
    m_distance = qBound(1.2f, m_distance - e->angleDelta().y() * 0.002f, 12.0f);
    update();
}

void EarthWidget::keyPressEvent(QKeyEvent *e)
{
    if      (e->key() == Qt::Key_Plus  || e->key() == Qt::Key_Equal) m_timeScale *= 1.5f;
    else if (e->key() == Qt::Key_Minus)                               m_timeScale /= 1.5f;
    else if (e->key() == Qt::Key_Space) m_timeScale = (m_timeScale == 0) ? 120.0f : 0.0f;
    QOpenGLWidget::keyPressEvent(e);
}
