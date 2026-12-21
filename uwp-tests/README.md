# uwp-tests

Pruebas de viabilidad del port UWP para Xbox. **No contienen nada del juego** (ni ROM, ni `Disc/`, ni `generated/`).

## dawn-triangle

Una app UWP mínima que crea una instancia de Dawn con backend D3D12, una superficie sobre el `CoreWindow` y dibuja un triángulo.

- **Fondo verde oscuro**: Dawn creó instancia, adaptador, dispositivo y superficie.
- **Triángulo rojo**: además se compiló el shader (WGSL a HLSL con `d3dcompiler_47.dll`) y se dibujó.
- **Registro**: `LocalState\dawn-test.log` dentro de los datos de la app (se baja desde Device Portal > File explorer).

### Cómo correrla

1. Copia estos archivos al fork, en la rama `uwp`:
   - `uwp-tests/` (esta carpeta)
   - `.github/workflows/uwp-dawn-test.yml`
2. En GitHub: **Actions > UWP Dawn triangle test > Run workflow** (rama `uwp`).
3. Cuando termine, descarga el artefacto `DawnTriangle-uwp-x64`: trae `DawnTriangle.appx` y `DawnTriangle-test.cer`.
4. En Device Portal de la Xbox (Dev Mode): **Add** y sube el `.appx`. Si pide certificado, usa el `.cer`.
5. Abre la app. Revisa el color de fondo, el triángulo y el log.

### Qué puede salir mal

- La API de Dawn cambia seguido; el workflow fija un commit (`08ce708`), pero aun así puede fallar la compilación y habrá que ajustar `main.cpp`.
- La Xbox puede rechazar el paquete firmado con el certificado de prueba.
- El compilador de shaders (`d3dcompiler_47.dll`) en la consola no está probado.
