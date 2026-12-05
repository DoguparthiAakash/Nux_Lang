inline const char* windowsIR = R"(
@_fltused = global i32 0
declare dllimport ptr @GetStdHandle(i32)
declare dllimport i32 @WriteFile(ptr,ptr,i32,ptr,ptr)
declare dllimport void @ExitProcess(i32) noreturn
declare dllimport ptr @GetProcessHeap()
declare dllimport ptr @HeapAlloc(ptr,i32,i64)
declare dllimport i32 @HeapFree(ptr,i32,ptr)
define internal void @nux_write(ptr %p,i32 %n){
 %len = alloca i32
 %h = call ptr @GetStdHandle(i32 -11)
 %ok = call i32 @WriteFile(ptr %h,ptr %p,i32 %n,ptr %len,ptr null)
 %w = load i32,ptr %len
 %short = icmp ne i32 %w,%n
 %failed = icmp eq i32 %ok,0
 %bad = or i1 %short,%failed
 call void @check(i1 %bad)
 ret void
}
define internal void @nux_exit(i32 %code) noreturn {
 call void @ExitProcess(i32 %code)
 unreachable
}
define internal ptr @nux_alloc(i64 %size){
 %h = call ptr @GetProcessHeap()
 %p = call ptr @HeapAlloc(ptr %h,i32 0,i64 %size)
 ret ptr %p
}
define internal void @nux_free(ptr %p){
 %h = call ptr @GetProcessHeap()
 %ok = call i32 @HeapFree(ptr %h,i32 0,ptr %p)
 ret void
}
)";
inline const char* deviceIR = R"(
declare void @nux_write(ptr,i32) nounwind
declare void @nux_exit(i32) noreturn nounwind
declare ptr @nux_alloc(i64) nounwind
declare void @nux_free(ptr) nounwind
)";
inline const char* commonIR = R"(
%data = type {ptr,i32,i32}
%option = type {i1,i8}
define internal void @check(i1 %bad){
 br i1 %bad,label %error,label %ok
error:
 call void @nux_exit(i32 1)
 unreachable
ok:
 ret void
}
define internal void @number(i64 %v,i1 %negative){
 %buf = alloca [21 x i8]
 %neg = sub i64 0,%v
 %abs = select i1 %negative,i64 %neg,i64 %v
 br label %loop
loop:
 %x = phi i64 [%abs,%0],[%q,%loop]
 %i = phi i32 [20,%0],[%prev,%loop]
 %r = urem i64 %x,10
 %d = trunc i64 %r to i8
 %ascii = add i8 %d,48
 %p = getelementptr i8,ptr %buf,i32 %i
 store i8 %ascii,ptr %p
 %q = udiv i64 %x,10
 %prev = sub i32 %i,1
 %done = icmp eq i64 %q,0
 br i1 %done,label %end,label %loop
end:
 %sign = getelementptr i8,ptr %buf,i32 %prev
 store i8 45,ptr %sign
 %start = select i1 %negative,i32 %prev,i32 %i
 %text = getelementptr i8,ptr %buf,i32 %start
 %len = sub i32 21,%start
 call void @nux_write(ptr %text,i32 %len)
 ret void
}
define internal void @drop(%data %v){
 %cap = extractvalue %data %v,2
 %owned = icmp ne i32 %cap,0
 br i1 %owned,label %free,label %end
free:
 %p = extractvalue %data %v,0
 call void @nux_free(ptr %p)
 br label %end
end:
 ret void
}
define internal %data @allocate(i32 %len,i32 %cap){
 %size = zext i32 %cap to i64
 %p = call ptr @nux_alloc(i64 %size)
 %bad = icmp eq ptr %p,null
 call void @check(i1 %bad)
 %a = insertvalue %data poison,ptr %p,0
 %b = insertvalue %data %a,i32 %len,1
 %c = insertvalue %data %b,i32 %cap,2
 ret %data %c
}
define internal void @copybytes(ptr %dst,%data %src){
 %p = extractvalue %data %src,0
 %n = extractvalue %data %src,1
 br label %test
test:
 %i = phi i32 [0,%0],[%next,%copy]
 %more = icmp ult i32 %i,%n
 br i1 %more,label %copy,label %end
copy:
 %from = getelementptr i8,ptr %p,i32 %i
 %to = getelementptr i8,ptr %dst,i32 %i
 %byte = load i8,ptr %from
 store volatile i8 %byte,ptr %to
 %next = add i32 %i,1
 br label %test
end:
 ret void
}
define internal %data @concat(%data %a,%data %b){
 %x = extractvalue %data %a,1
 %y = extractvalue %data %b,1
 %n = add i32 %x,%y
 %bad = icmp uge i32 %n,2147483647
 call void @check(i1 %bad)
 %cap = add i32 %n,1
 %r = call %data @allocate(i32 %n,i32 %cap)
 %p = extractvalue %data %r,0
 %tail = getelementptr i8,ptr %p,i32 %x
 call void @copybytes(ptr %p,%data %a)
 call void @copybytes(ptr %tail,%data %b)
 ret %data %r
}
define internal void @push(ptr %slot,i8 %byte){
 %v = load %data,ptr %slot
 %n = extractvalue %data %v,1
 %cap = extractvalue %data %v,2
 %full = icmp eq i32 %n,%cap
 br i1 %full,label %grow,label %append
grow:
 %bad = icmp uge i32 %cap,1073741824
 call void @check(i1 %bad)
 %double = mul i32 %cap,2
 %size = add i32 %double,1
 %new = call %data @allocate(i32 %n,i32 %size)
 %dst = extractvalue %data %new,0
 call void @copybytes(ptr %dst,%data %v)
 call void @drop(%data %v)
 br label %append
append:
 %buf = phi %data [%v,%0],[%new,%grow]
 %base = extractvalue %data %buf,0
 %ptr = getelementptr i8,ptr %base,i32 %n
 store i8 %byte,ptr %ptr
 %next = add i32 %n,1
 %result = insertvalue %data %buf,i32 %next,1
 store %data %result,ptr %slot
 ret void
}
define internal %option @at(%data %v,i64 %index){
 %n = extractvalue %data %v,1
 %size = zext i32 %n to i64
 %ok = icmp ult i64 %index,%size
 br i1 %ok,label %some,label %none
some:
 %base = extractvalue %data %v,0
 %p = getelementptr i8,ptr %base,i64 %index
 %v8 = load i8,ptr %p
 %result = insertvalue %option {i1 true,i8 0},i8 %v8,1
 ret %option %result
none:
 ret %option zeroinitializer
}
)";
inline const char* unicodeIR=R"(
define internal void @unicode(i32 %c){
 %buf = alloca [4 x i8]
 %a = icmp ult i32 %c,128
 %b = icmp ult i32 %c,2048
 %d = icmp ult i32 %c,65536
 %hi = select i1 %d,i32 3,i32 4
 %mid = select i1 %b,i32 2,i32 %hi
 %len = select i1 %a,i32 1,i32 %mid
 %ph = select i1 %d,i32 224,i32 240
 %pm = select i1 %b,i32 192,i32 %ph
 %prefix = select i1 %a,i32 0,i32 %pm
 br label %loop
loop:
 %i = phi i32 [%len,%0],[%index,%tail]
 %x = phi i32 [%c,%0],[%next,%tail]
 %index = sub i32 %i,1
 %done = icmp eq i32 %index,0
 br i1 %done,label %head,label %tail
tail:
 %bits = and i32 %x,63
 %v = or i32 %bits,128
 %byte = trunc i32 %v to i8
 %p = getelementptr i8,ptr %buf,i32 %index
 store i8 %byte,ptr %p
 %next = lshr i32 %x,6
 br label %loop
head:
 %first = or i32 %x,%prefix
 %start = trunc i32 %first to i8
 store i8 %start,ptr %buf
 call void @nux_write(ptr %buf,i32 %len)
 ret void
}
)";
