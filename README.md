# Fabric Installer Native Bootstrap

```powershell
cmake -S . -B build/local -G "Visual Studio 18 2026"
cmake --build build/local --config Release
```

Run the tests

```powershell
cmake --build build/local --config Release --target run-tests
```
