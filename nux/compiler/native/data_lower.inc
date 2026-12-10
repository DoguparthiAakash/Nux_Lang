// The absolute SDK path is embedded only in programs using the desktop adapter.
if(n=="data_host_lf"){ arity(0); return text("\n"); }
if(n=="data_i32_at"){
  arity(2);
  need(a.type=="bytes" && modules.count("datafiles"),"expected an integer column");
  S index=cast(b,"u64").ir, length=op("zext i32 "+field(a,1)+" to i64");
  check(op("icmp uge i64 "+index+","+op("udiv i64 "+length+",4")));
  S element=op("getelementptr i32,ptr "+field(a,0)+",i64 "+index);
  return {"i32",op("load i32,ptr "+element+",align 1")};
}
if(n=="data_host_status" || n=="data_host_call" || n=="data_host_column"){
  need(!dataRuntimePath.empty() && !tiny && modules.count("datafiles"),
       "datafiles requires the hosted Windows x64 SDK");
  intrinsics.insert("@nux_last_data_status = internal global i32 0\n");
  if(n=="data_host_status"){
    arity(0);
    return {"i32",op("load i32, ptr @nux_last_data_status")};
  }
  arity(3);
  need(b.type=="string" && args[2].type=="string","data operation expects string arguments");
  intrinsics.insert("declare ptr @LoadLibraryExW(ptr,ptr,i32)\n");
  intrinsics.insert("declare ptr @GetProcAddress(ptr,ptr)\n");
  intrinsics.insert("declare i32 @FreeLibrary(ptr)\n");
  const S dllBytes(reinterpret_cast<const char*>(dataRuntimePath.c_str()),
                   (dataRuntimePath.size()+1)*sizeof(wchar_t));
  S path=field(text(dllBytes),0);
  S handle=op("call ptr @LoadLibraryExW(ptr "+path+",ptr null,i32 2048)");
  check(op("icmp eq ptr "+handle+",null"));
  S func=op("call ptr @GetProcAddress(ptr "+handle+",ptr "+field(text("nx_data"),0)+")");
  check(op("icmp eq ptr "+func+",null"));
  S out=slot("string");
  S status=op("call i32 "+func+"("+typed(cast(a,"i32"))+",ptr "+field(b,0)+",i32 "+field(b,1)+
              ",ptr "+field(args[2],0)+",i32 "+field(args[2],1)+",ptr "+out+")");
  emit("call i32 @FreeLibrary(ptr "+handle+")");
  emit("store i32 "+status+",ptr @nux_last_data_status");
  check(op("icmp eq i32 "+status+",2"));
  return temp(n=="data_host_column"?"bytes":"string",op("load %data,ptr "+out));
}
