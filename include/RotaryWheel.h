#pragma once
#ifdef _WIN32
#ifdef WHEEL_BUILD
#define WHEEL_API __declspec(dllexport)
#else
#define WHEEL_API __declspec(dllimport)
#endif
#else
#define WHEEL_API __attribute__((visibility("default")))
#endif
extern "C" {
enum WheelResult {
    WHEEL_OK=0, ///< Success.
    WHEEL_INVALID=-1, ///< Invalid argument or insufficient port enumeration buffer.
    WHEEL_CLOSED=-2, ///< Device not connected.
    WHEEL_IO=-3, ///< Communication, file access, or task startup failed.
    WHEEL_TIMEOUT=-4, ///< Positioning timed out.
    WHEEL_BUSY=-5, ///< Device busy or motion detected during calibration.
    WHEEL_FAULT=-6, ///< The drive reported a fault.
    WHEEL_NO_HOME=-7, ///< Home position not calibrated.
    WHEEL_CANCELLED=-8, ///< Motion cancelled.
    WHEEL_STOP_UNKNOWN=-9, ///< Stop not confirmed. Check the device in person.
};

enum WheelDirection {
    WHEEL_SHORTEST=0, ///< Shortest path.
    WHEEL_CLOCKWISE=1, ///< Clockwise.
    WHEEL_COUNTERCLOCKWISE=-1, ///< Counterclockwise.
};

typedef struct WheelConfig {
    double speedLimit; ///< Wheel speed limit in degrees per second (default 6000).
    double tolerance; ///< Position tolerance in degrees (default 1).
    int baud; ///< Serial baud rate in bits per second (default 921600).
    int motorId; ///< Motor address (default 1).
    int speedRamp; ///< Cached speed ramp (default 0). A value of -1 indicates an unconfirmed write.
} WheelConfig;

typedef struct WheelStatus {
    double angle; ///< Wheel angle relative to home in degrees [0, 360), or -1 if uncalibrated.
    int station; ///< Station 1 to 6 within tolerance, or 0 if unmatched or uncalibrated.
    int temperature; ///< Motor temperature in degrees Celsius.
    int fault; ///< Drive fault flags. Zero means no reported fault.
    int running; ///< 1 while the sequence is active, including dwell periods, otherwise 0.
    int lastResult; ///< 0 before startup or while running. After exit, the WheelResult error or cancellation code.
} WheelStatus;

/**
 * @brief List the system's serial ports.
 * @param[out] buffer Newline-separated port names terminated by a null character.
 * @param capacity Buffer size in bytes. Pass (nullptr, 0) to query the required size.
 * @return Required bytes including the null terminator, or a negative error code.
 */
WHEEL_API int Wheel_Enumerate(char* buffer, int capacity);

/**
 * @brief Open the serial port and verify communication.
 * @param port Serial port path, e.g. /dev/cu.usbserial-240.
 * @param baud Baud rate. The serial format is fixed at 8N1.
 * @param motorId Motor address (1 to 255).
 * @return 0 on success or a negative error code.
 * @note Recalibrate station 1 after each connection.
 */
WHEEL_API int Wheel_Open(const char* port, int baud = 921600, int motorId = 1);

/**
 * @brief Request a stop, release the port, clear calibration, and close the log.
 * @return 0 on success or WHEEL_STOP_UNKNOWN if the stop was not confirmed.
 * @note Waits for the sequence thread to exit. Call before unloading the library or exiting the application.
 */
WHEEL_API int Wheel_Close(void);

/**
 * @brief Check communication with the drive.
 * @return 1 if the drive responds with a valid reply, otherwise 0.
 */
WHEEL_API int Wheel_IsConnected(void);

/**
 * @brief Move synchronously to the specified station. Requires calibration.
 * @param station Target station (1 to 6).
 * @param direction Direction for this move. See WheelDirection.
 * @return 0 when the position is stable and the drive reports no fault, or a negative error code.
 * @note Shortest-path mode selects clockwise for an exact 180-degree move.
 */
WHEEL_API int Wheel_MoveTo(int station, int direction = WHEEL_CLOCKWISE);

/**
 * @brief Cancel motion, request a stop, and wait for the sequence thread to exit.
 * @return 0 on acknowledgment, WHEEL_CLOSED if disconnected, or WHEEL_STOP_UNKNOWN if unconfirmed.
 * @note After starting a sequence, the same thread can call this function. To interrupt a blocking move, call from another thread.
 * @warning A stop acknowledgment does not guarantee standstill. This function cannot replace a hardware emergency stop.
 */
WHEEL_API int Wheel_Stop(void);

/**
 * @brief Set the current position as station 1 for this connection only.
 * @return 0 on success or a negative error code.
 * @note Align the wheel with station 1 and verify that it is stationary before calling.
 */
WHEEL_API int Wheel_SetHome(void);

/**
 * @brief Move synchronously to the calibrated home position (station 1).
 * @param direction Direction for this move. See WheelDirection.
 * @return Same as Wheel_MoveTo(1, direction).
 */
WHEEL_API int Wheel_GoHome(int direction = WHEEL_CLOCKWISE);

/**
 * @brief Start a repeating clockwise sequence (1, 2, 3, 1) asynchronously. Requires calibration.
 * @param dwell1Ms 1 Dwell time at station 1 in milliseconds.
 * @param dwell2Ms 2 Dwell time at station 2 in milliseconds.
 * @param dwell3Ms 3 Dwell time at station 3 in milliseconds.
 * @return 0 as soon as the sequence starts, or a negative error code. Use Wheel_GetStatus to check progress and outcome.
 * @note Dwell times must be nonnegative. Timing starts on first entry into tolerance. Wheel_Stop interrupts the dwell and stops the sequence.
 */
WHEEL_API int Wheel_RunSequence(int dwell1Ms = 500, int dwell2Ms = 500, int dwell3Ms = 500);

/**
 * @brief Jog synchronously. No calibration required.
 * @param direction Clockwise (1) or counterclockwise (-1).
 * @param degrees Wheel travel in degrees (0.001 to 360).
 * @return 0 when the position is stable and the drive reports no fault, or a negative error code.
 * @note Jog speed is capped at the lower of the configured limit and 40 degrees per second.
 */
WHEEL_API int Wheel_Jog(int direction, double degrees = 1.0);

/**
 * @brief Set the wheel speed limit for subsequent moves.
 * @param wheelLimitDegPerSec Wheel speed limit in degrees per second (default 6000).
 * @return 0 on success or a negative error code.
 * @warning Stay within the operating limits of the hardware.
 */
WHEEL_API int Wheel_SetSpeed(double wheelLimitDegPerSec = 6000.0);

/**
 * @brief Write the speed ramp to drive RAM and verify it by reading it back.
 * @param speedRamp Nonnegative raw value. The default of 0 removes the ramp limit. Actual acceleration depends on hardware and load.
 * @return 0 on success or a negative error code if disconnected, busy, or unable to verify the write.
 */
WHEEL_API int Wheel_SetSpeedRamp(int speedRamp = 0);

/**
 * @brief Set the tolerance for station detection and positioning.
 * @param degrees Allowed deviation on either side of the target in degrees (0.001 inclusive to 30 exclusive).
 * @return 0 on success or a negative error code.
 */
WHEEL_API int Wheel_SetTolerance(double degrees = 1.0);

/**
 * @brief Read the local SDK configuration. No connection required.
 * @param[out] out Pointer to the configuration structure.
 * @return 0 on success or WHEEL_INVALID for a null pointer.
 * @note Connection parameters reflect the last valid request.
 */
WHEEL_API int Wheel_GetConfig(WheelConfig* out);

/**
 * @brief Read device feedback and SDK sequence status.
 * @param[out] out Pointer to the status structure.
 * @return 0 on success. Check out->fault separately. If disconnected or communication fails, only running and lastResult are valid.
 */
WHEEL_API int Wheel_GetStatus(WheelStatus* out);

/**
 * @brief Enable or disable communication logging. Disabled by default.
 * @param enabled 0 Zero disables logging. Any nonzero value enables it.
 * @return 0 on success or WHEEL_IO if the log file cannot be opened.
 * @note The SDK writes RotaryWheel.log in the current working directory.
 */
WHEEL_API int Wheel_SetLogEnabled(int enabled = 0);
}
