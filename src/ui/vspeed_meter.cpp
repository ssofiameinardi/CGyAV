#include "vspeed_meter.h"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <array>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace UI
{

    VSpeedMeter::VSpeedMeter(const glm::vec2 &pos,
                             const glm::vec2 &size,
                             Graphics::Shaders::Shader *shader)
        : hud::InstrumentBase(pos, size, shader),
          last_altitude_ft_(0.0f),
          vspeed_filtered_(0.0f),
          smoothing_alpha_(0.15f),
          first_update_(true)
    {
    }

    VSpeedMeter::~VSpeedMeter()
    {
        cleanup();
    }

    bool VSpeedMeter::initializeOpenGL()
    {
        // Crear VAO y VBO (usamos los del base)
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);

        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);

        // Reservar buffer grande para geometría dinámica
        glBufferData(GL_ARRAY_BUFFER, 16384 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);

        // Configurar atributo de posición (solo coordenadas 2D)
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void *)0);

        glBindVertexArray(0);

        return true;
    }

    void VSpeedMeter::cleanup()
    {
        clean();
    }

    void VSpeedMeter::initialize()
    {
        if (!initializeOpenGL())
        {
            std::cerr << "Failed to initialize VSpeedMeter OpenGL resources" << std::endl;
        }
    }

    void VSpeedMeter::update(const hud::FlightData &data)
    {
        // En el primer update, inicializamos sin calcular velocidad
        if (first_update_)
        {
            last_altitude_ft_ = data.altitude;
            vspeed_filtered_ = 0.0f;
            first_update_ = false;
            return;
        }

        // Usar directamente el vertical_speed que viene de FlightData
        // El dato ya viene en ft/min desde el FDM
        float raw_vspeed = data.vertical_speed;

        // Aplicar suavizado exponencial
        vspeed_filtered_ = smoothing_alpha_ * raw_vspeed + (1.0f - smoothing_alpha_) * vspeed_filtered_;

        // Aplicar zona muerta para evitar ruido
        if (std::abs(vspeed_filtered_) < DEADZONE)
        {
            vspeed_filtered_ = 0.0f;
        }

        // Clamping a rango válido
        vspeed_filtered_ = std::clamp(vspeed_filtered_, MIN_VSPEED, MAX_VSPEED);

        // Actualizar altitud anterior
        last_altitude_ft_ = data.altitude;

        updateModelMatrix();
    }

    void VSpeedMeter::drawDigit7Segment(std::vector<float> &vertices, char digit, float cx, float cy, float w, float h)
    {
        if (digit < '0' && digit != '-')
            return;
        if (digit > '9' && digit != '-')
            return;

        float hw = w / 2.0f;
        float hh = h / 2.0f;
        float pad = w * 0.15f;

        auto push_line = [&](float x1, float y1, float x2, float y2)
        {
            vertices.push_back(x1);
            vertices.push_back(y1);
            vertices.push_back(x2);
            vertices.push_back(y2);
        };

        if (digit == '-')
        {
            push_line(cx - hw + pad, cy, cx + hw - pad, cy);
            return;
        }

        // Mapa de segmentos para dígitos 0-9
        static const unsigned char seg_map[10] = {
            0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};

        unsigned char mask = seg_map[digit - '0'];

        // Dibujar cada segmento según el mapa
        if (mask & 0x01)
            push_line(cx - hw + pad, cy + hh, cx + hw - pad, cy + hh);                  // Segmento A (top)
        if (mask & 0x02)
            push_line(cx + hw, cy + hh - pad, cx + hw, cy + pad);                       // Segmento B (top-right)
        if (mask & 0x04)
            push_line(cx + hw, cy - pad, cx + hw, cy - hh + pad);                       // Segmento C (bottom-right)
        if (mask & 0x08)
            push_line(cx - hw + pad, cy - hh, cx + hw - pad, cy - hh);                  // Segmento D (bottom)
        if (mask & 0x10)
            push_line(cx - hw, cy - hh + pad, cx - hw, cy - pad);                       // Segmento E (bottom-left)
        if (mask & 0x20)
            push_line(cx - hw, cy + pad, cx - hw, cy + hh - pad);                       // Segmento F (top-left)
        if (mask & 0x40)
            push_line(cx - hw + pad, cy, cx + hw - pad, cy);                            // Segmento G (middle)
    }

    void VSpeedMeter::generateDisplayGeometry(std::vector<float> &vertices)
    {
        auto push_line = [&](float x1, float y1, float x2, float y2)
        {
            vertices.push_back(x1);
            vertices.push_back(y1);
            vertices.push_back(x2);
            vertices.push_back(y2);
        };

        // Dimensiones del display
        float posX = DISPLAY_POS_X;
        float posY = DISPLAY_POS_Y;
        float barWidth = DISPLAY_WIDTH;
        float barHeight = DISPLAY_HEIGHT;

        // 1. Dibujar marco rectangular
        push_line(posX - barWidth / 2, posY - barHeight / 2, posX + barWidth / 2, posY - barHeight / 2); // bottom
        push_line(posX - barWidth / 2, posY + barHeight / 2, posX + barWidth / 2, posY + barHeight / 2); // top
        push_line(posX - barWidth / 2, posY - barHeight / 2, posX - barWidth / 2, posY + barHeight / 2); // left
        push_line(posX + barWidth / 2, posY - barHeight / 2, posX + barWidth / 2, posY + barHeight / 2); // right

        // 2. Calcular offset de la cinta móvil
        float vspeed_range = MAX_VSPEED - MIN_VSPEED; // 4000 ft/min total
        float pixelsPerUnit = barHeight / vspeed_range;
        float tapeOffset = vspeed_filtered_ * pixelsPerUnit;

        // 3. Dibujar escala móvil (ticks y números)
        float fixedIndicatorY = posY;

        // Dibujar desde -3000 hasta +3000 para tener suficiente rango
        for (int val = -3000; val <= 3000; val += 100)
        {
            // Calcular posición Y de este valor en la cinta móvil
            float valueOffset = val * pixelsPerUnit;
            float y = fixedIndicatorY + valueOffset - tapeOffset;

            // Solo dibujar si está dentro del área visible
            if (y < posY - barHeight / 2 - 0.05f || y > posY + barHeight / 2 + 0.05f)
                continue;

            // Determinar si es marca mayor (cada 500 ft/min)
            bool isMajor = (val % 500 == 0);

            float tickLen = isMajor ? barWidth * 0.3f : barWidth * 0.15f;

            // Tick izquierdo
            push_line(posX - barWidth / 2, y, posX - barWidth / 2 + tickLen, y);
            // Tick derecho
            push_line(posX + barWidth / 2 - tickLen, y, posX + barWidth / 2, y);

            // Números solo en las marcas mayores
            if (isMajor && val != 0)
            {
                char buf[8];
                snprintf(buf, sizeof(buf), "%d", val / 100); // Mostrar en cientos
                std::string numStr = buf;

                float numDigitW = 0.015f;
                float numDigitH = 0.025f;
                float numSpacing = 0.005f;

                // Posición del número (lado derecho)
                float numX = posX + barWidth / 2 + 0.025f;
                float numY = y;

                // Dibujar cada dígito
                for (size_t j = 0; j < numStr.size(); j++)
                {
                    char c = numStr[j];
                    float cx = numX + j * (numDigitW + numSpacing) + numDigitW / 2.0f;
                    drawDigit7Segment(vertices, c, cx, numY, numDigitW, numDigitH);
                }
            }
        }

        // 4. Dibujar línea indicadora fija en el centro
        push_line(posX - barWidth / 2 - 0.02f, fixedIndicatorY, posX + barWidth / 2 + 0.02f, fixedIndicatorY);

        // 5. Dibujar valor digital actual debajo del display
        char buf[32];
        snprintf(buf, sizeof(buf), "%.0f", vspeed_filtered_);
        std::string s = buf;

        float digitW = 0.035f;
        float digitH = 0.055f;
        float spacing = 0.010f;

        int n = (int)s.size();
        float totalW = n * digitW + (n - 1) * spacing;
        float startX = posX - totalW / 2.0f;
        float centerY = posY - barHeight / 2 - 0.12f;

        float xcur = startX;
        for (char ch : s)
        {
            drawDigit7Segment(vertices, ch, xcur + digitW / 2.0f, centerY, digitW, digitH);
            xcur += digitW + spacing;
        }
    }

    void VSpeedMeter::render()
    {
        auto *shader = shader_;
        if (!shader || !shader->isCompiled())
        {
            std::cerr << "VSpeedMeter: shader not available or not compiled" << std::endl;
            return;
        }

        // Guardar estado GL
        GLboolean depthWasEnabled = glIsEnabled(GL_DEPTH_TEST);

        // Preparar el renderizado
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        shader->use();

        // Configurar matriz de proyección ortográfica
        glm::mat4 projection = glm::ortho(-1.0f, 1.0f, -1.0f, 1.0f);
        shader->setMat4("projection", projection);

        // Color verde para el HUD
        shader->setVec3("color", glm::vec3(0.0f, 1.0f, 0.0f));
        shader->setFloat("alpha", 0.8f);

        // Generar geometría
        std::vector<float> vertices;
        generateDisplayGeometry(vertices);

        if (!vertices.empty())
        {
            // Actualizar VBO con nueva geometría
            glBindVertexArray(vao_);
            glBindBuffer(GL_ARRAY_BUFFER, vbo_);
            glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_DYNAMIC_DRAW);

            // Renderizar
            glLineWidth(2.0f);
            glDrawArrays(GL_LINES, 0, (int)vertices.size() / 2);
            glLineWidth(1.0f);

            glBindVertexArray(0);
        }

        // Restaurar estado GL
        if (depthWasEnabled)
            glEnable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
    }

    void VSpeedMeter::updateModelMatrix()
    {
        // Usar matriz identidad, las coordenadas ya están en espacio de pantalla
        model_matrix_ = glm::mat4(1.0f);
    }

} // namespace UI
