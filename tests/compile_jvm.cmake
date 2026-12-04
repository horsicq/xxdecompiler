cmake_minimum_required(VERSION 3.20)
if(NOT DEFINED GENERATOR OR NOT DEFINED JAVAC OR NOT DEFINED JAVA OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "GENERATOR, JAVAC, JAVA and OUTPUT_DIR are required")
endif()
file(MAKE_DIRECTORY "${OUTPUT_DIR}/original" "${OUTPUT_DIR}/generated")
set(input "${OUTPUT_DIR}/original/JvmFixture.java")
file(WRITE "${input}" [=[
public class JvmFixture {
    public static int Counter;
    public int value;
    public static int Add(int a,int b){return a+b;}
    public static int Arithmetic(int a){return(a+7)*3;}
    public static int Branch(int a){if(a<0)return-1;if(a==0)return 0;return 1;}
    public static int Sum(int n){int sum=0;for(int i=0;i<n;++i)sum+=i;return sum;}
    public static int Table(int a){switch(a){case 0:return 10;case 1:return 20;case 2:return 30;default:return-1;}}
    public static int Lookup(int a){switch(a){case-100:return 1;case 7:return 2;case 1000:return 3;default:return-1;}}
    public static long Wide(long a){return a*3L+7L;}
    public static int Divide(int a,int b){return a/b;}
    public static float Floating(float a){return(a+1.5f)*2.0f;}
    public static double DoubleMath(double a){return(a+1.5)*2.0;}
    public static int Narrow(int a){return(byte)a;}
    public static int FromDouble(double a){return(int)a;}
    public static long LongShift(long a,int n){return a>>>n;}
    public static int Shift(int a,int n){return a>>>n;}
    public static int Compare(double a,double b){if(a>b)return 1;if(a==b)return 0;return-1;}
    public static int Reference(Object a,Object b){return a==b?1:0;}
    public static String Text(){return "a\u0000b\n\"\\";}
    public static int Call(int a){return Add(a,5);}
    public static int Abs(int a){return Math.abs(a);}
    public static int Length(String a){return a.length();}
    public static int InterfaceSize(java.util.List<?> a){return a.size();}
    public static int Next(){return++Counter;}
    public static int Once(){int a=Next();return a+a;}
    public static int CounterValue(){return Counter;}
    public static void SetCounter(int a){Counter=a;}
    public int GetValue(){return value;}
    public void SetValue(int a){value=a;}
    public static int Caught(int a){try{return 10/a;}catch(ArithmeticException e){return-1;}}
    public static synchronized int Synchronized(){return Counter;}
    public static Object Allocate(){return new Object();}
    public static String Concat(int a){return "number="+a;}
}
]=])
execute_process(COMMAND "${JAVAC}" -encoding UTF-8 -g:none -d "${OUTPUT_DIR}/original" "${input}" RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "JVM fixture compilation failed: ${output}\n${error}")
endif()
set(source "${OUTPUT_DIR}/generated/JvmFixture.java")
execute_process(COMMAND "${GENERATOR}" --emit-jvm "${OUTPUT_DIR}/original/JvmFixture.class" "${source}" RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "Class-file decompilation failed: ${output}\n${error}")
endif()
execute_process(COMMAND "${JAVAC}" -encoding UTF-8 -classpath "${OUTPUT_DIR}/generated" -d "${OUTPUT_DIR}/generated" "${source}" RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "Generated JVM Java compilation failed: ${output}\n${error}")
endif()
execute_process(COMMAND "${JAVA}" -cp "${OUTPUT_DIR}/generated" JvmFixture RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "Generated JVM execution failed: ${output}\n${error}")
endif()
message(STATUS "${output}")
