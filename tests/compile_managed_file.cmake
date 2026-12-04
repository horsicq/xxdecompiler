cmake_minimum_required(VERSION 3.20)
if(NOT DEFINED LOADER OR NOT DEFINED ASSEMBLY OR NOT DEFINED COMPILER OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "LOADER, ASSEMBLY, COMPILER and OUTPUT_DIR are required")
endif()
file(MAKE_DIRECTORY "${OUTPUT_DIR}")
set(source "${OUTPUT_DIR}/ManagedRoundTrip.cs")
file(WRITE "${source}" "namespace Demo { public static class Program {\nprivate static int storedValue = 5;\n")
set(selectors
    "Demo.Program::Add(System.Int32,System.Int32)System.Int32"
    "Demo.Program::Arithmetic(System.Int32)System.Int32"
    "Demo.Program::Branch(System.Int32)System.Int32"
    "Demo.Program::Sum(System.Int32)System.Int32"
    "Demo.Program::Dispatch(System.Int32)System.Int32"
    "Demo.Program::Wide(System.Int64)System.Int64"
    "Demo.Program::CheckedAdd(System.Int32)System.Int32"
    "Demo.Program::Divide(System.Int32,System.Int32)System.Int32"
    "Demo.Program::Floating(System.Double)System.Double"
    "Demo.Program::Call(System.Int32)System.Int32"
    "Demo.Program::SetStoredValue(System.Int32)System.Void"
    "Demo.Program::GetStoredValue()System.Int32"
    "Demo.Program::Echo()System.String"
    "Demo.Program::HostCall()System.Void"
    "Demo.Program::Main()System.Int32")
set(index 0)
foreach(selector IN LISTS selectors)
    set(fragment "${OUTPUT_DIR}/method_${index}.cs")
    execute_process(COMMAND "${LOADER}" "${ASSEMBLY}" --decompile "${selector}" --output "${fragment}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "Managed metadata decompilation failed for ${selector} (${status}): ${output}\n${error}")
    endif()
    file(READ "${fragment}" method_source)
    file(APPEND "${source}" "${method_source}\n")
    math(EXPR index "${index} + 1")
endforeach()
file(APPEND "${source}" [=[
} }
public static class ManagedRoundTrip {
    private static void Check(bool condition, string name) {
        if (!condition) throw new System.Exception("Round-trip failure: " + name);
    }
    public static int Main() {
        Check(Demo.Program.Add(7, -2) == 5, "Add");
        Check(Demo.Program.Add(int.MaxValue, 1) == int.MinValue, "unchecked Add");
        Check(Demo.Program.Arithmetic(7) == 42, "Arithmetic");
        Check(Demo.Program.Arithmetic(int.MaxValue) == int.MinValue + 18, "unchecked Arithmetic");
        Check(Demo.Program.Branch(-8) == -1 && Demo.Program.Branch(0) == 0 && Demo.Program.Branch(9) == 1, "Branch");
        Check(Demo.Program.Sum(0) == 0 && Demo.Program.Sum(5) == 10 && Demo.Program.Sum(100) == 4950, "Sum");
        Check(Demo.Program.Dispatch(0) == 10 && Demo.Program.Dispatch(1) == 20 && Demo.Program.Dispatch(2) == 30 &&
              Demo.Program.Dispatch(-1) == -1 && Demo.Program.Dispatch(10) == -1, "Dispatch");
        Check(Demo.Program.Wide(10000000000L) == 30000000007L, "Wide");
        Check(Demo.Program.CheckedAdd(4) == 5, "CheckedAdd");
        bool overflow = false;
        try { Demo.Program.CheckedAdd(int.MaxValue); } catch (System.OverflowException) { overflow = true; }
        Check(overflow, "checked overflow");
        Check(Demo.Program.Divide(-8, 3) == -2, "Divide");
        bool divide = false;
        try { Demo.Program.Divide(5, 0); } catch (System.DivideByZeroException) { divide = true; }
        Check(divide, "division exception");
        Check(Demo.Program.Floating(2.25) == 7.5 && double.IsNaN(Demo.Program.Floating(double.NaN)), "Floating");
        Check(Demo.Program.Call(9) == 14, "Call");
        Check(Demo.Program.GetStoredValue() == 5, "field load");
        Demo.Program.SetStoredValue(73);
        Check(Demo.Program.GetStoredValue() == 73, "field store");
        Check(Demo.Program.Echo() == "managed sample", "Echo");
        Demo.Program.HostCall();
        Check(Demo.Program.Main() == 79, "Main");
        System.Console.WriteLine("Managed PE source round-trip passed");
        return 0;
    }
}
]=])
file(TO_NATIVE_PATH "${source}" native_source)
file(TO_NATIVE_PATH "${OUTPUT_DIR}/ManagedRoundTrip.exe" native_executable)
execute_process(COMMAND "${CMAKE_COMMAND}" -E env --unset=LIB "${COMPILER}" /nologo /checked+
    /main:ManagedRoundTrip "/out:${native_executable}" "${native_source}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "Managed PE generated C# compilation failed (${status}): ${output}\n${error}")
endif()
if(DEFINED RUNTIME AND NOT RUNTIME STREQUAL "")
    set(run_command "${RUNTIME}" "${OUTPUT_DIR}/ManagedRoundTrip.exe")
else()
    set(run_command "${OUTPUT_DIR}/ManagedRoundTrip.exe")
endif()
execute_process(COMMAND ${run_command} RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "Managed PE generated C# execution failed (${status}): ${output}\n${error}")
endif()
message(STATUS "${output}")
