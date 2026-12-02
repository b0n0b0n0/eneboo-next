# Port de Eneboo a iPhone y iPad

## Estado inicial

El núcleo de Eneboo está en este repositorio. Los módulos funcionales se encuentran en el equipo `192.168.0.210`, bajo `/Users/b0n0/Docker`, y no se copiarán ni modificarán automáticamente desde aquí.

Módulos localizados:

- `flfactppal`: clientes, proveedores, fiscalidad y formas de pago.
- `flfactalma`: artículos, stocks, almacenes y tarifas.
- `flfacturac`: presupuestos, pedidos, albaranes y facturas.
- `flfactteso`: recibos, pagos y devoluciones.
- `flfact_tpv`: tickets y venta directa.
- `flfactinfo`: informes.

El inventario remoto contiene aproximadamente 238 scripts QSA, 238 formularios `.ui` y 230 tablas `.mtd`.

El análisis del bundle importado confirma que la compatibilidad mínima debe cubrir `FLSqlCursor`, `FLSqlQuery`, `FLUtil`, `FLFieldDB`, `FLTableDB`, `MessageBox`, `FLDomDocument` y `FLReportViewer`. Los formularios usan principalmente `QWidget`, `QToolButton`, `QGroupBox`, `QTabWidget`, `QLineEdit` y controles de tabla; esos nombres se tratarán como una API de presentación, no como widgets Qt ejecutados directamente en iOS.

## Dependencias observadas

```text
flfactppal
├── flfactalma
├── flfacturac
│   └── flfactteso
└── flfact_tpv
```

`flfactinfo` se mantiene como módulo de informes y debe analizarse junto con el motor Kugar del núcleo.

## Estrategia de port

1. Congelar un inventario reproducible de los módulos y sus manifiestos `.mod`.
2. Separar el runtime en capas: datos, QSA, metadatos y presentación.
3. Mantener QSA para reglas de negocio compatibles, sustituyendo los wrappers Qt Widgets por una API de UI adaptada a iOS/iPadOS.
4. Convertir progresivamente las pantallas `.ui` a una presentación táctil; no ejecutar formularios Qt Widgets sin adaptación.
5. Mantener los módulos nativos y hardware de escritorio fuera de la primera versión móvil.
6. Validar primero un vertical pequeño: `flfactppal` y consulta/edición de clientes, antes de abordar facturación, almacén y TPV.

La primera entidad móvil implementada es `Customer`, basada en `modules/flfactppal/tables/clientes.mtd`. Conserva `codcliente` como identidad y valida los campos obligatorios y la longitud máxima del código.

También existe un `CustomerRepository` asíncrono con implementación en memoria para pruebas y una `CustomerListView` SwiftUI compatible con iOS 16/iPadOS 16. La conexión remota a PostgreSQL queda deliberadamente separada de esta primera capa.

El adaptador `URLSessionCustomerRepository` usa un contrato HTTP sencillo (`GET /customers?search=...` y `PUT /customers/{codcliente}`), probado con respuestas 200, 204 y 503 simuladas. Ese contrato es un punto de integración: todavía hay que implementarlo en el servidor Eneboo antes de conectar una instalación real.

La especificación está en `api/openapi.yaml` y exige Bearer/JWT. El FastCGI histórico no se utiliza porque acepta llamadas QSA arbitrarias y no ofrece autenticación adecuada para una app móvil.

`URLSessionCustomerRepository` recibe un proveedor asíncrono de tokens y añade `Authorization: Bearer ...` a las operaciones de lectura y escritura; esta ruta está cubierta por pruebas con `URLProtocol` simulado.

Los tokens pueden almacenarse con `KeychainAccessTokenStore`; la app no necesita persistir credenciales en preferencias ni en archivos.

`URLSessionAuthenticationService` implementa `POST /auth/login`, guarda el JWT recibido en Keychain y permite cerrar sesión eliminándolo. Las respuestas 200 y 401 están cubiertas por pruebas.

`ModuleResourceCatalog` indexa y lee los recursos `.qs`, `.ui` y `.mtd` de los módulos empaquetados, incluyendo texto ISO-8859-1 heredado. Esto deja preparado el punto de entrada para el runtime QSA móvil.

`QSAScriptRuntime` ejecuta funciones JavaScript compatibles con la sintaxis básica de QSA mediante JavaScriptCore. El acceso a objetos Eneboo se mantiene explícito y deberá añadirse mediante adaptadores seguros (`FLSqlCursor`, `FLUtil`, etc.) antes de ejecutar scripts empresariales completos.

`QSAHostBridge` ya expone de forma controlada `util.translate` y `util.sqlSelect`; el puente se prueba con un script QSA que consulta un registro. El siguiente adaptador será `FLSqlCursor` con lectura, filtros y actualización transaccional.

## Puntos de entrada del cargador actual

El flujo existente está principalmente en `src/scripts/sys.qs`:

- `loadModules()` coordina la carga general.
- `loadModulesDef()` procesa la definición del módulo.
- `importFiles()` incorpora recursos `.ui`, `.qs` y `.mtd`.
- `sys.isLoadedModule()` comprueba dependencias ya cargadas.

`src/scripts/flmodules.qs` también descubre y registra los recursos de un módulo en las carpetas `forms/`, `tables/` y `scripts/`. En iOS/iPadOS, este flujo puede conservarse como un cargador de recursos empaquetados, sustituyendo la búsqueda libre en disco y la creación de widgets Qt por un registro de recursos y una capa de presentación móvil.

## Restricciones móviles

- La app no debe cargar librerías C++ dinámicas arbitrarias en tiempo de ejecución.
- Los módulos QSA y sus recursos deben estar empaquetados y versionados de forma controlada.
- El acceso directo a la base de datos debe sustituirse por una capa segura de servicio o por un protocolo diseñado para móvil.
- La impresión POS, puertos serie y otros periféricos deben tratarse como integraciones separadas.
