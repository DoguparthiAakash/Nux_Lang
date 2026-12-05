// Console-only ABIs. No dynamic loader or C startup on Linux.
inline const char *linux32IR = R"(
declare ptr @nux_alloc(i64)
declare void @nux_free(ptr)
define void @_start() naked noreturn {
 call void asm sideeffect "andl $$-16, %esp; call nux_start", ""()
 unreachable
}
define internal void @nux_exit(i32 %code) noreturn {
 call void asm sideeffect "int $$128", "{eax},{ebx},~{memory}"(i32 1,i32 %code)
 unreachable
}
define internal void @nux_write(ptr %base,i32 %size) {
entry:
 br label %loop
loop:
 %p = phi ptr [%base,%entry],[%next,%advance],[%p,%write]
 %n = phi i32 [%size,%entry],[%left,%advance],[%n,%write]
 %done = icmp eq i32 %n,0
 br i1 %done,label %end,label %write
write:
 %r = call i32 asm sideeffect "int $$128", "={eax},0,{ebx},{ecx},{edx},~{memory},~{flags}"(i32 4,i32 1,ptr %p,i32 %n)
 %retry = icmp eq i32 %r,-4
 br i1 %retry,label %loop,label %advance
advance:
 %bad = icmp sle i32 %r,0
 call void @check(i1 %bad)
 %next = getelementptr i8,ptr %p,i32 %r
 %left = sub i32 %n,%r
 br label %loop
end:
 ret void
}
)";
inline const char *win32IR = R"(
@_fltused = global i32 0
declare ptr @nux_alloc(i64)
declare void @nux_free(ptr)
declare dllimport x86_stdcallcc ptr @"\01_GetStdHandle"(i32)
declare dllimport x86_stdcallcc i32 @"\01_WriteFile"(ptr,ptr,i32,ptr,ptr)
declare dllimport x86_stdcallcc void @"\01_ExitProcess"(i32) noreturn
define internal void @nux_exit(i32 %code) noreturn {
 call x86_stdcallcc void @"\01_ExitProcess"(i32 %code)
 unreachable
}
define internal void @nux_write(ptr %p,i32 %n){
 %len = alloca i32
 store i32 0,ptr %len
 %h = call x86_stdcallcc ptr @"\01_GetStdHandle"(i32 -11)
 %ok = call x86_stdcallcc i32 @"\01_WriteFile"(ptr %h,ptr %p,i32 %n,ptr %len,ptr null)
 %w = load i32,ptr %len
 %short = icmp ne i32 %w,%n
 %failed = icmp eq i32 %ok,0
 %bad = or i1 %short,%failed
 call void @check(i1 %bad)
 ret void
}
)";
inline const char *macIR = R"(
declare ptr @nux_alloc(i64)
declare void @nux_free(ptr)
declare void @_exit(i32) noreturn
declare i64 @write(i32,ptr,i64)
define internal void @nux_exit(i32 %code) noreturn {
 call void @_exit(i32 %code)
 unreachable
}
define internal void @nux_write(ptr %p,i32 %n){
 %size = zext i32 %n to i64
 %sent = call i64 @write(i32 1,ptr %p,i64 %size)
 %bad = icmp ne i64 %sent,%size
 call void @check(i1 %bad)
 ret void
}
)";
