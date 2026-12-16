#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Código QR para el alta de la contraseña secundaria en modo app: lleva la
// dirección otpauth:// que escanea la app autenticadora.
//
// Un solo formato, que alcanza para esa dirección: versión 5 (37x37 módulos),
// corrección de errores L y modo byte, hasta 106 bytes de texto.
namespace QrCode {

constexpr int Size = 37;
constexpr int MaxBytes = 106;

// modules[y * Size + x] = 1 si el módulo es oscuro.  false si el texto no entra.
bool Encode(const std::string& text, std::vector<std::uint8_t>& modules);

} // namespace QrCode
