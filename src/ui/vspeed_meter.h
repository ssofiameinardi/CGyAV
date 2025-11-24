#ifndef VSPEED_METER_H
#define VSPEED_METER_H

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
extern "C"
{
#include <glad/glad.h>
#include <GLFW/glfw3.h>
}
#include <memory>
#include <vector>

#include "graphics/shaders/shader_manager.h"
#include "hud/instrumentbase.h"
#include "hud/huddef.h"

namespace UI
{

    /**
     * @brief Indicador de velocidad vertical (Vertical Speed Indicator - VSI)
     * 
     * Muestra la velocidad vertical del avión en formato de cinta móvil
     * con escala graduada. La visualización es similar a un VSI real,
     * mostrando ascenso/descenso en pies por minuto.
     */
    class VSpeedMeter : public hud::InstrumentBase
    {
    private:
        // Estado interno
        float last_altitude_ft_;    // Última altitud registrada [ft]
        float vspeed_filtered_;     // Velocidad vertical filtrada [ft/min]
        float smoothing_alpha_;     // Factor de suavizado exponencial
        bool first_update_;         // Flag para primer update

        // Configuración de escala
        static constexpr float MIN_VSPEED = -2000.0f;  // [ft/min]
        static constexpr float MAX_VSPEED = 2000.0f;   // [ft/min]
        static constexpr float DEADZONE = 50.0f;       // [ft/min] zona muerta para evitar ruido

        // Dimensiones del display (en coordenadas normalizadas)
        static constexpr float DISPLAY_WIDTH = 0.12f;
        static constexpr float DISPLAY_HEIGHT = 0.6f;
        static constexpr float DISPLAY_POS_X = -0.85f;
        static constexpr float DISPLAY_POS_Y = 0.0f;

        // Métodos auxiliares
        bool initializeOpenGL();
        void cleanup();
        void generateDisplayGeometry(std::vector<float> &vertices);
        void drawDigit7Segment(std::vector<float> &vertices, char digit, float cx, float cy, float w, float h);

    protected:
        void updateModelMatrix() override;

    public:
        VSpeedMeter(const glm::vec2 &pos,
                    const glm::vec2 &size,
                    Graphics::Shaders::Shader *shader);
        ~VSpeedMeter();

        // Ciclo de vida
        void initialize() override;
        void update(const hud::FlightData &data) override;
        void render() override;

        /**
         * @brief Obtiene la velocidad vertical actual filtrada
         * @return Velocidad vertical en pies por minuto [ft/min]
         */
        float getVerticalSpeed() const { return vspeed_filtered_; }
    };

} // namespace UI

#endif // VSPEED_METER_H
