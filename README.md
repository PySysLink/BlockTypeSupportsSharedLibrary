# BlockTypeSupportsSharedLibrary

The configured `InputPortTypes` and `OutputPortTypes` determine the number and
types of ports. The shared-library entry point has one common C++ ABI signature
for every block:

```cpp
#include <BlockTypeSupports/SharedLibrarySupport/SharedLibraryBlockApi.h>

extern "C" void computeOutputs(
    const std::shared_ptr<PySysLinkBase::SampleTime>& sampleTime,
    double currentTime,
    bool isMinorStep,
    const std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& inputs,
    std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& outputs)
{
    outputs[0] = std::get<int>(inputs[0]) + 1;
}
```

`inputs` and `outputs` use `PySysLinkBase::FullySupportedSignalValue`, so the
same entry point handles any supported port count and type combination. The
output vector is initialized to the configured output count and types before
the call; assign each output using the configured type and index.

For a typed user function, the API header provides `InvokeTypedFunction`.
Compile a thin exported adapter that binds the user's function at build time:

```cpp
#include <memory>
#include <string>
#include <tuple>

#include <BlockTypeSupports/SharedLibrarySupport/SharedLibraryBlockApi.h>

std::tuple<int, double, std::string> userCompute(
    std::shared_ptr<PySysLinkBase::SampleTime> sampleTime,
    double currentTime,
    bool isMinorStep,
    int inputA,
    double inputB)
{
    return {inputA, inputB, std::to_string(currentTime)};
}

extern "C" void computeOutputs(
    const std::shared_ptr<PySysLinkBase::SampleTime>& sampleTime,
    double currentTime,
    bool isMinorStep,
    const std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& inputs,
    std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& outputs)
{
    BlockTypeSupports::SharedLibrarySupport::InvokeTypedFunction<&userCompute>(
        sampleTime, currentTime, isMinorStep, inputs, outputs);
}
```

The typed function may have any number of supported input arguments and tuple
outputs. Their compile-time types and order must match the configured port
types and order. The adapter uses `std::get<T>` rather than type-name strings;
an incorrect type configuration raises `std::bad_variant_access`.

Configure the block with `SharedLibraryPath` (the `.so` path) and
`ComputeFunctionName` (`computeOutputs` in the example). The library and
function are resolved once when the block is constructed. The compute path
does not inspect port type-name strings.

The adapter and block library use C++ types and therefore require a compatible
C++ ABI (compiler, standard library, and build settings) between the two
libraries. The existing port API returns cloned signal values, so input
retrieval still incurs copies.

The installed block-library manifest defines a `SharedLibrary` block with
these configuration values:

| Parameter | Type | Meaning |
|---|---|---|
| `SharedLibraryPath` | `string` | Path to the user-provided `.so` |
| `ComputeFunctionName` | `string` | Exported entry-point name |
| `ZeroCrossingsFunctionName` | `string` | Exported zero crossings function, or empty |
| `InputPortTypes` | `string[]` | One port type per input, e.g. `FullySupportedSignalValue.int` |
| `OutputPortTypes` | `string[]` | One port type per output, in the same format |
| `SampleTime` | `double` | Discrete sample time; `-1` inherits it |

Port counts come from the lengths of the type arrays. A positive `SampleTime`
creates a discrete sample time; the default `-1` allows the simulation to
resolve an inherited sample time, either continuous or discrete. In continuous
time the function is also called for the intermediate steps of the solver, with
`isMinorStep` set, and `sampleTime->GetDiscreteSampleTime()` is not available.

## Zero crossings

In continuous time, the solver can step over the instant when a block changes
its behavior. To make it stop there, export a second function and set its name
in `ZeroCrossingsFunctionName`. It gives one or more values that change sign at
those instants:

```cpp
std::vector<double> userZeroCrossings(
    std::shared_ptr<PySysLinkBase::SampleTime> sampleTime,
    double currentTime,
    double input)
{
    return {input - 1.0, input + 1.0};
}

extern "C" void zeroCrossingsOfBlock(
    const std::shared_ptr<PySysLinkBase::SampleTime>& sampleTime,
    double currentTime,
    const std::vector<BlockTypeSupports::SharedLibrarySupport::SignalValue>& inputs,
    std::vector<double>& values)
{
    BlockTypeSupports::SharedLibrarySupport::InvokeTypedZeroCrossings<&userZeroCrossings>(
        sampleTime, currentTime, inputs, values);
}
```

The typed function returns a `double` or a `std::vector<double>`. It must always
return the same number of values. The solver calls it many times while it looks
for the instant, also with times that go back, so it must not change the state
of the block. It is not used with a discrete sample time.

## High-level C++ blocks

The toolkit plugin offers two ways to build a shared-library block. Both
produce a low-level `SharedLibraryBlocks/SharedLibrary` block in the model's
`build/shared_library` directory.

`CppBlockEmbedded` takes a `Code` property containing a typed function named
`computeOutputs`. Its signature must take sample time, current time, minor-step
status, followed by one parameter for each input port, and return a `std::tuple`
with one value for each output port. The plugin generates an exported
`ComputeFunctionName` adapter around that function and builds it with CMake.
For example:

```cpp
std::tuple<double> computeOutputs(
    std::shared_ptr<PySysLinkBase::SampleTime> sampleTime,
    double currentTime,
    bool isMinorStep,
    int input)
{
    return {currentTime + input};
}
```

If the code also defines a typed function named `zeroCrossings`, with the same
parameters except `isMinorStep`, it gives the zero crossings of the block:

```cpp
double zeroCrossings(
    std::shared_ptr<PySysLinkBase::SampleTime> sampleTime,
    double currentTime,
    int input)
{
    return input - 1.0;
}
```

`CMakeBlock` takes a `ProjectDirectory` and `TargetName`. The project must
define a shared-library target with that name and export the configured
`ComputeFunctionName` using the generic entry-point signature shown above, and
the `ZeroCrossingsFunctionName` if it is set. The
project configures and links its own dependencies (including PySysLinkBase and
the shared-library support headers); `CMakeConfigureArguments` can pass
additional `-D` options to CMake. The plugin configures the project directly
and uses CMake's File API to locate the built target artifact.

Both require CMake, a C++17 compiler, and the PySysLinkBase and
BlockTypeSupportsSharedLibrarySupport CMake packages. Project directories may
be absolute or relative to the `.pslk` file. C++ source and build errors are
reported as block-compilation errors.