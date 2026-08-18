# Sistema IoT de Control de Accesos y Logística (ESP32 + Firebase + Dashboard)

## 📌 Descripción del Proyecto
Sistema embebido de control de accesos y monitoreo logístico en tiempo real utilizando un microcontrolador ESP32 programado en C++. La solución integra lectura de sensores RFID, conexión Wi-Fi, sincronización con Firebase y un Dashboard web interactivo para la visualización y análisis de datos de acceso.

## 🛠️ Arquitectura y Tecnologías
* **Hardware & Firmware:** ESP32 (C++ / Arduino Framework en VS Code), Lector RFID MFRC522, LCD I2C, LEDs y Buzzer.
* **Base de Datos & Nube:** Firebase Realtime Database.
* **Frontend / Dashboard Web:** Panel de control interactivo para visualización de métricas de acceso, historial de eventos e indicadores de estado en tiempo real.

## ⚙️ Funcionalidades Principales
1. **Lectura y Validación RFID:** Verificación de credenciales en tiempo real en puntos clave (entrada, almacén, salida).
2. **Sincronización Cloud:** Envío inmediato de logs y registros a Firebase Realtime Database vía Wi-Fi.
3. **Dashboard Web Interactivo:** Visualización centralizada de indicadores de accesos permitidos/denegados, gráficos de tráfico e historial de eventos.
4. **Alertas Locales:** Notificaciones acústicas y visuales en hardware mediante pantalla LCD I2C y buzzer.

## 👨‍💻 Autor
**Hilder Joel Velarde Chimbor**  
Estudiante de Ingeniería de Sistemas (9.º Ciclo) - Universidad César Vallejo  
LinkedIn: https://www.linkedin.com/in/hilder-joel-velarde-chimbor-130189276
Dashboard Web: github.com/hjvelardev/sistema-iot-dashboard-web
