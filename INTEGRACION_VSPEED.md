# Integración del VSpeedMeter (Indicador de Velocidad Vertical)

## Resumen de Cambios

Se han adaptado los archivos `vspeedMeter.h` y `vspeedMeter.cpp` originales para integrarlos completamente al proyecto del simulador de vuelo. Los archivos adaptados se encuentran en:

- **Header**: `src/ui/vspeed_meter.h`
- **Implementación**: `src/ui/vspeed_meter.cpp`

---

## Principales Modificaciones

### 1. **Herencia de `InstrumentBase`**
   - El `VSpeedMeter` ahora hereda de `hud::InstrumentBase`, siguiendo el mismo patrón que `PitchLadder` y `BankAngleIndicator`
   - Implementa los métodos virtuales puros: `initialize()`, `update()`, `render()`

### 2. **Uso del Namespace `UI`**
   - Toda la clase está ahora dentro del namespace `UI` para mantener consistencia con los demás instrumentos del HUD

### 3. **Integración con el Sistema de Datos de Vuelo**
   - **ANTES**: Calculaba la velocidad vertical manualmente desde `cameraPosY` y `deltaTime`
   - **AHORA**: Usa directamente `hud::FlightData::vertical_speed` que proviene del FDM (Flight Dynamics Model)
   - El método `update()` ahora recibe `const hud::FlightData &data` en lugar de parámetros individuales

### 4. **Sistema de Shaders Unificado**
   - **ANTES**: Creaba su propio `ShaderManager` interno
   - **AHORA**: Recibe un shader compartido (`Graphics::Shaders::Shader*`) en el constructor, como los demás instrumentos
   - Utiliza el shader del proyecto en lugar de cargar uno propio

### 5. **Gestión de Recursos OpenGL**
   - Usa los buffers heredados de `InstrumentBase` (`vao_`, `vbo_`)
   - Implementa `cleanup()` que llama al método `clean()` del padre
   - No gestiona texturas (se removió `m_bgTex`, `m_needleTex` ya que el diseño es vectorial)

### 6. **Sistema de Coordenadas**
   - Utiliza coordenadas normalizadas consistentes con el resto del proyecto
   - La matriz de proyección se pasa desde el sistema principal
   - `updateModelMatrix()` usa matriz identidad (las coordenadas ya están en espacio de pantalla)

### 7. **Unidades de Medida**
   - **ANTES**: Trabajaba en m/s internamente
   - **AHORA**: Trabaja en ft/min (feet per minute), la unidad estándar de aviación
   - Rango: -2000 a +2000 ft/min
   - Zona muerta: 50 ft/min para evitar ruido

---

## Cómo Integrar en main.cpp

Para usar el instrumento en tu simulador, sigue estos pasos:

### 1. **Incluir el Header**
```cpp
#include "ui/vspeed_meter.h"
```

### 2. **Declarar el Miembro en tu Clase de Aplicación**
```cpp
// En la sección de miembros privados, junto a bank_angle_indicator_ y pitch_ladder_
std::unique_ptr<UI::VSpeedMeter> vspeed_meter_;
```

### 3. **Crear el Shader (si no existe)**
```cpp
// Durante la inicialización, donde creas los shaders de HUD
auto vspeed_shader = shader_manager_->createShader(
    "vspeed_shader",
    "shaders/vertex_hud.glsl",  // Usa el mismo shader de HUD
    "shaders/fragment_hud.glsl"
);
```

### 4. **Inicializar el Instrumento**
```cpp
// Después de crear bank_angle_indicator_ y pitch_ladder_
vspeed_meter_ = std::make_unique<UI::VSpeedMeter>(
    glm::vec2(0.0f, 0.0f),  // Posición (no se usa en este instrumento)
    glm::vec2(1.0f, 1.0f),  // Tamaño (no se usa en este instrumento)
    vspeed_shader
);
vspeed_meter_->initialize();
vspeed_meter_->set_projection(projection_hud_);  // Matriz ortográfica del HUD
```

### 5. **Actualizar en el Loop Principal**
```cpp
// En tu método de update, después de obtener FlightData
hud::FlightData flight_data = /* obtener de physics/FDM */;
vspeed_meter_->update(flight_data);
```

### 6. **Renderizar en el Frame**
```cpp
// En tu método de render, junto con los demás instrumentos del HUD
vspeed_meter_->render();
```

### 7. **Liberar Recursos al Salir**
```cpp
// En cleanup o destructor
if (vspeed_meter_) {
    vspeed_meter_->clean();
    vspeed_meter_.reset();
}
```

---

## Modificaciones al Makefile (si es necesario)

Si el Makefile no detecta automáticamente los archivos nuevos, agrega:

```makefile
# En la sección de archivos fuente
SOURCES += src/ui/vspeed_meter.cpp
```

---

## Verificación de Dependencias

El `VSpeedMeter` depende de:

1. **`hud::FlightData`** - Estructura definida en `include/hud/huddef.h`
   - Debe contener el campo `vertical_speed` en ft/min

2. **`hud::InstrumentBase`** - Clase base en `include/hud/instrumentbase.h`
   - Debe estar correctamente implementada

3. **`Graphics::Shaders::Shader`** - Sistema de shaders del proyecto
   - Debe soportar las uniformes: `projection`, `model`, `color`

4. **Shaders de HUD** - `vertex_hud.glsl` y `fragment_hud.glsl`
   - Deben estar disponibles en la carpeta `shaders/`

---

## Diferencias Clave con la Versión Original

| Aspecto | Versión Original | Versión Integrada |
|---------|------------------|-------------------|
| Namespace | Ninguno | `UI::` |
| Clase Base | Ninguna | `hud::InstrumentBase` |
| Datos de Entrada | `cameraPosY`, `deltaTime` | `hud::FlightData` |
| Cálculo de VSpeed | Manual (derivada de posición) | Directo desde FDM |
| Unidades | m/s | ft/min |
| Shader | Propio (`ShaderManager`) | Compartido del proyecto |
| Texturas | Usaba texturas | Solo geometría vectorial |
| Inicialización | `init(startY)` | `initialize()` + `update(data)` |

---

## Ventajas de la Nueva Implementación

✅ **Consistencia**: Sigue el patrón de diseño del resto de instrumentos  
✅ **Precisión**: Usa datos directos del FDM en lugar de aproximaciones  
✅ **Mantenibilidad**: Código más limpio y organizado  
✅ **Integración**: Se integra naturalmente con el sistema de HUD existente  
✅ **Recursos**: Comparte shaders y sistemas con otros instrumentos  

---

## Notas Adicionales

- El instrumento se posiciona automáticamente en la esquina izquierda de la pantalla (`DISPLAY_POS_X = -0.85f`)
- La escala es de tipo "cinta móvil" similar a los VSI reales de aviación
- El suavizado exponencial evita cambios bruscos en la lectura
- La zona muerta de 50 ft/min evita jitter cuando el avión está estable
- El display digital debajo del instrumento muestra el valor exacto en ft/min

---

## Solución de Problemas

### El instrumento no se muestra
- Verifica que el shader esté compilado correctamente
- Asegúrate de llamar a `set_projection()` con la matriz ortográfica del HUD

### Lectura errática o con mucho ruido
- Ajusta `smoothing_alpha_` (0.15 por defecto, valores menores = más suavizado)
- Ajusta `DEADZONE` (50 ft/min por defecto)

### El valor no coincide con el movimiento del avión
- Verifica que `hud::FlightData::vertical_speed` esté en ft/min
- Comprueba que el FDM esté calculando correctamente la velocidad vertical

---

## Archivos a Eliminar (Opcionales)

Una vez integrado correctamente, puedes eliminar los archivos originales:
- `verticalSpeed/vspeedMeter.h`
- `verticalSpeed/vspeedMeter.cpp`
- La carpeta `verticalSpeed/` completa si está vacía
