# Sistema IoT de Control de Acceso y Aforo

Proyecto final de Tendencias (Universidad Nacional de Colombia, sede Manizales).

Sistema simulado que cuenta las personas que entran y salen de un espacio (salón, biblioteca), muestra el aforo en tiempo real, guarda cada evento y permite analizar las horas pico. Se comunica por MQTT en los dos sentidos.

**Integrantes:** Juan Manuel Lotero Rojo, Juan Camilo Jimenez Morales

## Arquitectura

```mermaid
flowchart LR
    S[2 x HC-SR04] --> E[ESP32 en Wokwi]
    E --> L[LCD + LEDs + Buzzer]
    E -- MQTT evento/estado --> B[(Broker HiveMQ)]
    B --> N[Node-RED]
    N --> D[(SQLite)]
    N --> U[Dashboard web]
    U -- comandos --> N
    N -- MQTT comando --> B
    B --> E
```

1. Dos sensores ultrasónicos detectan el paso de una persona. Si se activa A y luego B es una **entrada**; si es B y luego A, una **salida**.
2. El ESP32 actualiza el contador, el LCD, los LEDs y el buzzer, y publica un evento JSON por MQTT.
3. Node-RED recibe el evento, lo guarda en SQLite y actualiza el dashboard.
4. Desde el dashboard se envían comandos al ESP32 (`reset`, `max:N`).

### Tópicos MQTT

Prefijo: `uni/aforo/<tu-prefijo>`

| Tópico | Sentido | Contenido |
|---|---|---|
| `/evento` | ESP32 → Node-RED | `{"tipo":"entrada","aforo":3,"max":5}` |
| `/estado` | ESP32 → Node-RED | Aforo actual (retenido) |
| `/comando` | Node-RED → ESP32 | `reset` o `max:N` |

## Tecnologías

ESP32 (Wokwi), C++ (Arduino), PubSubClient, MQTT (HiveMQ), Node-RED, SQLite, node-red-dashboard.

## Estructura del repositorio

```
├── firmware/sketch.ino      Código del ESP32
├── wokwi/                   diagram.json y libraries.txt del circuito
├── nodered/flows.json       Flujos de Node-RED
└── docs/                    Informe y capturas
```

## Cómo ejecutarlo

### 1. Simulación en Wokwi

1. Crea un proyecto **ESP32** en [wokwi.com](https://wokwi.com).
2. Copia `wokwi/diagram.json` y `wokwi/libraries.txt` en las pestañas del mismo nombre, y `firmware/sketch.ino` en `sketch.ino`.
3. **Cambia el prefijo** en el código (línea `BASE`) por uno propio y único, sin barra final. El broker es público: si usas el mismo prefijo que otra persona, se mezclan los mensajes.
4. Pulsa ▶. El serial debe mostrar `MQTT conectado`.

### 2. Node-RED

Requisitos: [Node.js](https://nodejs.org) instalado.

```bash
npm install -g --unsafe-perm node-red
node-red
```

1. Abre http://localhost:1880.
2. Instala desde **☰ → Manage palette → Install**: `node-red-node-sqlite` y `node-red-dashboard`.
3. Crea la carpeta `C:\aforo` (la base de datos se crea sola dentro de ella). En otro sistema, ajusta la ruta en el nodo de base de datos.
4. **☰ → Import** y carga `nodered/flows.json`.
5. En los nodos MQTT, cambia el tópico por tu prefijo (`<prefijo>/evento`, `/estado`, `/comando`).
6. Pulsa **Deploy** y abre http://localhost:1880/ui.

### 3. Probar

Con la simulación corriendo, haz clic sobre cada HC-SR04 y ajusta su distancia:

- **Entrada:** sensor A a 30 cm, luego B a 30 cm, y después ambos a 200 cm.
- **Salida:** primero B, luego A.
- **Aforo lleno:** al llegar al máximo se enciende el LED rojo y suena el buzzer.
- **Comandos:** desde el dashboard, "Reiniciar contador" y "Aforo maximo".

## Limitaciones

- Funciona en simulación; con hardware real habría que calibrar los sensores.
- Usa un broker público sin autenticación ni cifrado.
- Dos sensores solo detectan bien el paso de una persona a la vez.

## Mejoras futuras

- Alertas externas (Telegram o correo) al llegar al aforo máximo.
- MQTT con autenticación y TLS.
- Predicción de ocupación a partir del historial.
- Varios espacios en un mismo dashboard.
