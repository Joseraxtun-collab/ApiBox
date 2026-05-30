#ifndef CLIENTE_BOX_H
#define CLIENTE_BOX_H

#include <string>
#include "json.hpp"

struct ClienteBox {
    int id;
    std::string nombre;
    std::string telefono;
    int edad;
    double peso_lbs;
    std::string division;  // Ejemplo: "SEMIPESADO"
    std::string perfil;    // Ejemplo: "Amateur" o "Profesional"
    std::string estado;    // Ejemplo: "Activo" o "Inactivo"
    std::string notas;     // Historial médico o récords
};

// Macro de nlohmann/json para la conversión automática de datos
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ClienteBox, id, nombre, telefono, edad, peso_lbs, division, perfil, estado, notas)

#endif