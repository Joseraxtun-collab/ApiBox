#include <iostream>
#include <vector>
#include <fstream>
#include <algorithm>
#include <mutex>
#include <sstream>
#include "httplib.h"
#include "json.hpp"
#include "cliente_box.h"

using namespace std;
using namespace httplib;
using json = nlohmann::json;

// Base de datos en memoria y herramientas de sincronización
vector<ClienteBox> clientes_db;
int proximo_id = 1;
mutex db_mutex;
const string archivo_datos = "clientes_box.dat";

// Guarda el estado actual en el archivo físico
void guardar_clientes_con_lock_adquirido() {
    json j_array = json::array();
    for (const auto& c : clientes_db) {
        j_array.push_back(c);
    }

    ofstream archivo(archivo_datos);
    if (archivo.is_open()) {
        archivo << j_array.dump(4);
        archivo.close();
    }
    else {
        cerr << "Error al guardar en disco: " << archivo_datos << endl;
    }
}

// Carga los registros persistentes al arrancar el servidor
void cargar_clientes() {
    lock_guard<mutex> lock(db_mutex);
    ifstream archivo(archivo_datos);

    if (archivo.is_open()) {
        try {
            json j_array_leido;
            archivo >> j_array_leido;
            if (j_array_leido.is_array()) {
                for (const auto& j_cliente : j_array_leido) {
                    ClienteBox c = j_cliente.get<ClienteBox>();
                    clientes_db.push_back(c);
                    if (c.id >= proximo_id) {
                        proximo_id = c.id + 1;
                    }
                }
            }
            cout << "Registros cargados correctamente desde " << archivo_datos << endl;
        }
        catch (const exception& e) {
            cerr << "Error al procesar el archivo JSON: " << e.what() << endl;
        }
        archivo.close();
    }
    else {
        cout << "No se encontro base de datos previa. Iniciando sistema limpio." << endl;
    }
}

int main(void) {
    Server svr;
    cargar_clientes();

    // CONFIGURACIÓN DE ENDPOINTS DE LA API

    // POST: Inscribir Atleta
    svr.Post("/boxeador", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        try {
            json j_body = json::parse(req.body);

            // Validación estricta de estructura JSON entrante
            if (!j_body.contains("nombre") || !j_body.contains("telefono") ||
                !j_body.contains("edad") || !j_body.contains("peso_lbs") ||
                !j_body.contains("division") || !j_body.contains("perfil") ||
                !j_body.contains("estado") || !j_body.contains("notas")) {

                res.status = 400;
                res.set_content("Estructura JSON invalida o incompleta.", "text/plain; charset=utf-8");
                return;
            }

            ClienteBox c_nuevo;
            c_nuevo.nombre = j_body["nombre"].get<string>();
            c_nuevo.telefono = j_body["telefono"].get<string>();
            c_nuevo.edad = j_body["edad"].get<int>();
            c_nuevo.peso_lbs = j_body["peso_lbs"].get<double>();
            c_nuevo.division = j_body["division"].get<string>();
            c_nuevo.perfil = j_body["perfil"].get<string>();
            c_nuevo.estado = j_body["estado"].get<string>();
            c_nuevo.notas = j_body["notas"].get<string>();

            lock_guard<mutex> lock(db_mutex);
            c_nuevo.id = proximo_id++;
            clientes_db.push_back(c_nuevo);
            guardar_clientes_con_lock_adquirido();

            json j_respuesta = c_nuevo;
            res.set_content(j_respuesta.dump(4), "application/json; charset=utf-8");
            res.status = 201;
        }
        catch (const exception& e) {
            res.status = 500;
            res.set_content("Excepcion en el servidor al guardar el atleta.", "text/plain; charset=utf-8");
        }
        });

    // GET: Obtener todos los Atletas
    svr.Get("/boxeadores", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        lock_guard<mutex> lock(db_mutex);
        json j_respuesta = clientes_db;
        res.set_content(j_respuesta.dump(4), "application/json; charset=utf-8");
        });

    // PUT: Modificar Ficha de un Atleta
    svr.Put(R"(/boxeador/(\d+))", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_target = stoi(req.matches[1].str());

        try {
            json j_upd = json::parse(req.body);
            lock_guard<mutex> lock(db_mutex);

            auto it = find_if(clientes_db.begin(), clientes_db.end(), [id_target](const ClienteBox& c) { return c.id == id_target; });

            if (it != clientes_db.end()) {
                if (j_upd.contains("nombre")) it->nombre = j_upd["nombre"].get<string>();
                if (j_upd.contains("telefono")) it->telefono = j_upd["telefono"].get<string>();
                if (j_upd.contains("edad")) it->edad = j_upd["edad"].get<int>();
                if (j_upd.contains("peso_lbs")) it->peso_lbs = j_upd["peso_lbs"].get<double>();
                if (j_upd.contains("division")) it->division = j_upd["division"].get<string>();
                if (j_upd.contains("perfil")) it->perfil = j_upd["perfil"].get<string>();
                if (j_upd.contains("estado")) it->estado = j_upd["estado"].get<string>();
                if (j_upd.contains("notas")) it->notas = j_upd["notas"].get<string>();

                guardar_clientes_con_lock_adquirido();
                json j_respuesta = *it;
                res.set_content(j_respuesta.dump(4), "application/json; charset=utf-8");
            }
            else {
                res.status = 404;
                res.set_content("Atleta no localizado.", "text/plain; charset=utf-8");
            }
        }
        catch (const exception& e) {
            res.status = 400;
            res.set_content("Error al actualizar la informacion.", "text/plain; charset=utf-8");
        }
        });

    // DELETE: Eliminar Atleta permanentemente
    svr.Delete(R"(/boxeador/(\d+))", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_target = stoi(req.matches[1].str());

        lock_guard<mutex> lock(db_mutex);
        auto it = find_if(clientes_db.begin(), clientes_db.end(), [id_target](const ClienteBox& c) { return c.id == id_target; });

        if (it != clientes_db.end()) {
            clientes_db.erase(it);
            guardar_clientes_con_lock_adquirido();
            res.status = 204;
        }
        else {
            res.status = 404;
            res.set_content("Atleta no localizado.", "text/plain; charset=utf-8");
        }
        });

    // GET: Obtener un Atleta por ID
    svr.Get(R"(/boxeador/(\d+))", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        int id_target = stoi(req.matches[1].str());
        lock_guard<mutex> lock(db_mutex);

        auto it = find_if(clientes_db.begin(), clientes_db.end(), [id_target](const ClienteBox& c) { return c.id == id_target; });

        if (it != clientes_db.end()) {
            json j_respuesta = *it;
            res.set_content(j_respuesta.dump(4), "application/json; charset=utf-8");
        }
        else {
            res.status = 404;
            res.set_content("Atleta no localizado.", "text/plain; charset=utf-8");
        }
        });

    // GET: Métricas del Dashboard
    svr.Get("/dashboard/metricas", [&](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");

        lock_guard<mutex> lock(db_mutex);

        int total = clientes_db.size();
        int activos = 0, vencidos = 0, becados = 0, competidores = 0;

        for (const auto& c : clientes_db) {
            if (c.estado == "Activo")   activos++;
            if (c.estado == "Vencido")  vencidos++;
            if (c.estado == "Becado")   becados++;
            if (c.perfil == "Amateur" || c.perfil == "Profesional") competidores++;
        }

        json j_metricas = {
            {"total_atletas", total},
            {"activos",       activos},
            {"vencidos",      vencidos},
            {"becados",       becados},
            {"competidores",  competidores}
        };

        res.set_content(j_metricas.dump(4), "application/json; charset=utf-8");
        });

    // OPTIONS: Filtro CORS Preflight indispensable para navegadores modernos
    svr.Options(R"(.*)", [](const Request& req, Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.status = 204;
        });

    // GET: Renderizado raíz del Dashboard HTML
    svr.Get("/", [](const Request& req, Response& res) {
        ifstream archivo("index.html");
        if (archivo.is_open()) {
            stringstream buffer;
            buffer << archivo.rdbuf();
            res.set_content(buffer.str(), "text/html; charset=utf-8");
        }
        else {
            res.status = 500;
            res.set_content("Falta el archivo estatico index.html en la ruta del servidor.", "text/plain; charset=utf-8");
        }
        });

    // Cambia esto al final de tu Api.cpp:
    cout << "Servidor de UMG FIGHT CLUB iniciado en http://localhost:8081" << endl;
    svr.listen("0.0.0.0", 8081);
}