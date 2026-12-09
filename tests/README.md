# D3D9On12 tests

Google Test tests that drive a d3d9on12.dll through the D3D9 API. The
`d3d9on12test` target builds with the driver when D3D9On12 is the top-level
CMake project; set `D3D9ON12_BUILD_TESTS` to override that.

## Running

The build copies d3d9on12.dll next to `d3d9on12test.exe`, and the tests load
that copy by default:

```cmd
build\tests\RelWithDebInfo\d3d9on12test.exe
```

The test process preloads the driver, so d3d9.dll uses it instead of the
system driver. Nothing is installed or registered. Options, after any Google
Test options such as `--gtest_filter`:

- `--d3d9on12=<path>`: test another d3d9on12.dll, for example to compare
  against a build without a fix.
- `--debug-layer`: enable the D3D12 debug layer. Debug-layer errors fail the
  test that caused them.
- `--warp`: load the WARP redistributable from the `WARP` folder next to the
  tests. The default D3D9 adapter must be WARP (Microsoft Basic Render
  Driver), as on the hosted runners; 9on12 always uses the D3D9 adapter.

The tests run on the default D3D9 adapter. Tests that depend on a D3D12
capability skip, with the reason, when the device doesn't support it.

The test executable uses the D3D12 Agility SDK in the `D3D12` folder next to
it, unless the system D3D12 runtime is newer. The Agility SDK and WARP
versions are pinned in `packages.config`, and `nuget restore` on the
generated solution fetches them. The PR build runs the tests on WARP, with
and without the debug layer.

## Adding tests

Derive test fixtures from `D3D9On12Test` (see `D3D9On12Test.h`), which
provides the shared D3D9 device and its underlying D3D12 device.
