#pragma once

#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QElapsedTimer>
#include <QTimer>
#include <QMatrix4x4>
#include <QVector3D>
#include <QPoint>
#include <vector>

struct OrbitalShell {
    int   numPlanes;
    int   satsPerPlane;
    float altitudeKm;   // above Earth surface
    float inclDeg;      // inclination in degrees
    QVector3D color;    // satellite color for this shell
};

class EarthWidget : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core
{
    Q_OBJECT
public:
    explicit EarthWidget(QWidget *parent = nullptr);
    ~EarthWidget() override;

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    // Init helpers
    void buildEarthGeometry();
    void buildStarfield();
    void buildSatellites();
    void buildShaders();

    // Per-frame update
    void updateSatellitePositions(float timeSec);

    // Shader programs
    QOpenGLShaderProgram m_earthProg;
    QOpenGLShaderProgram m_atmProg;
    QOpenGLShaderProgram m_satProg;
    QOpenGLShaderProgram m_starProg;

    // Earth sphere
    QOpenGLVertexArrayObject m_earthVAO;
    QOpenGLBuffer            m_earthVBO{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer            m_earthEBO{QOpenGLBuffer::IndexBuffer};
    int m_earthIndexCount = 0;

    // Atmosphere (slightly larger sphere, same geometry reused)
    QOpenGLVertexArrayObject m_atmVAO;
    QOpenGLBuffer            m_atmVBO{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer            m_atmEBO{QOpenGLBuffer::IndexBuffer};

    // Stars
    QOpenGLVertexArrayObject m_starVAO;
    QOpenGLBuffer            m_starVBO{QOpenGLBuffer::VertexBuffer};
    int m_starCount = 0;

    // Satellites
    QOpenGLVertexArrayObject m_satVAO;
    QOpenGLBuffer            m_satVBO{QOpenGLBuffer::VertexBuffer};
    int m_satCount = 0;

    // Satellite orbital data: [radius, inclination, raan, phase, speed, r,g,b]
    struct SatData {
        float radius;
        float incl;
        float raan;
        float phase0;
        float speed;
        float cr, cg, cb;
    };
    std::vector<SatData>  m_satOrbits;
    std::vector<QVector3D> m_satPositions;  // updated each frame

    // Constellation shells definition
    std::vector<OrbitalShell> m_shells;

    // Camera
    float  m_yaw      = 30.0f;
    float  m_pitch    = 25.0f;
    float  m_distance = 3.5f;
    QPoint m_lastMouse;
    bool   m_dragging = false;

    // Time
    QElapsedTimer m_elapsed;
    QTimer        m_frameTimer;
    float         m_timeScale = 120.0f;  // simulation speed multiplier

    // Projection
    QMatrix4x4 m_proj;

    // Sun direction (slowly rotating)
    QVector3D sunDir() const;
};
