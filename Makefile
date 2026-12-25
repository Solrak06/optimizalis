# make            -> Optimizalis.exe
# make pruebas    -> compila y pasa las pruebas (en carpetas de mentira: no toca nada del ordenador)
# Con O=carpeta los .o van a otro sitio (por defecto obj/)
CXX = g++
O ?= obj
OPT ?= -O2
CXXFLAGS = -std=c++17 $(OPT) -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -I.
LIBS = -static -static-libgcc -static-libstdc++ -lgdiplus -loleacc -loleaut32 -lcomctl32 -lcomdlg32 -lshell32 -lshlwapi -lwindowscodecs -lole32 -luuid -lgdi32 -lmsimg32 -lbcrypt -ladvapi32 -luxtheme -ldwmapi -lpowrprof -lversion -lpsapi -lws2_32 -liphlpapi -luser32
LIS = Dibujo Ventana Iconos Ficha GuiUtil GuiAccesible Json Rutas Fecha Agenda Movil
MOTOR = Base Guarda Registro Borrado Indice Comprimidos Programas Analisis Puesta
APP = main Acciones Inicio Limpieza Espacio Buscar Programa Equipo Protegido Ajustes Ejemplo Telefono
EXE ?= Optimizalis.exe

$(EXE): $(LIS:%=$(O)/%.o) $(MOTOR:%=$(O)/%.o) $(APP:%=$(O)/%.o) $(O)/recursos.res | $(O)/default-manifest.o
	$(CXX) -mwindows -s -B$(O) -o $@ $^ $(LIBS)

$(O)/default-manifest.o: recursos/default-manifest.cpp | $(O)
	$(CXX) -c $< -o $@

# La cabecera precompilada va en $(O); si no valiera, g++ sigue buscando y usa la normal de lis/
PCH = $(O)/todo.hpp.gch
$(PCH): lis/todo.hpp | $(O)
	$(CXX) $(CXXFLAGS) -x c++-header $< -o $@

$(O)/%.o: lis/%.cpp $(wildcard lis/*.hpp) $(PCH)
	$(CXX) $(CXXFLAGS) -I$(O) -Ilis -include todo.hpp -c $< -o $@

$(O)/%.o: src/%.cpp $(wildcard lis/*.hpp) $(wildcard src/*.hpp) $(PCH)
	$(CXX) $(CXXFLAGS) -I$(O) -Ilis -include todo.hpp -c $< -o $@

$(O)/recursos.res: recursos/optimizalis.rc $(wildcard recursos/* recursos/letras/*) | $(O)
	windres -I recursos -O coff -o $@ $<

$(O)/test_motor.exe: pruebas/test_motor.cpp $(LIS:%=$(O)/%.o) $(MOTOR:%=$(O)/%.o)
	$(CXX) $(CXXFLAGS) -I$(O) -Ilis -include todo.hpp -o $@ $^ $(LIBS)

$(O)/test_interfaz.exe: pruebas/test_interfaz.cpp $(LIS:%=$(O)/%.o)
	$(CXX) $(CXXFLAGS) -I$(O) -Ilis -include todo.hpp -o $@ $^ $(LIBS)

interfaz: $(EXE) $(O)/test_interfaz.exe
	$(O)/test_interfaz.exe $(EXE) $(O)/prueba-interfaz

pruebas: $(O)/test_motor.exe
	$(O)/test_motor.exe $(O)/prueba-equipo

$(O):
	mkdir -p $@

.PHONY: pruebas interfaz
