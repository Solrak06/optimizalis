// Vacio a proposito. Algunos MinGW (WinLibs) enlazan solos un «default-manifest.o» con su manifiesto, que chocaba con
// diario.manifest. Con -B$(O) el enlazador encuentra antes este, y en el .exe queda solo el nuestro.
