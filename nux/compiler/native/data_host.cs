using System;
using System.Collections;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Text;
using System.Web.Script.Serialization;
using System.Xml;
using System.Xml.Linq;
using Microsoft.VisualBasic.FileIO;

internal static partial class DataHost {
    const int Limit = 32 * 1024 * 1024;
    static void Require(bool ok, string why) { if (!ok) throw new InvalidDataException(why); }
    static string Csv(string s) { return "\"" + s.Replace("\"", "\"\"") + "\""; }
    static void Row(IEnumerable<string> cells) { Console.WriteLine(string.Join(",", cells.Select(Csv))); }
    static XElement Part(ZipArchive zip, string name) {
        var e = zip.GetEntry(name);
        Require(e != null && e.Length <= Limit, "missing or oversized Office part: " + name);
        var cfg = new XmlReaderSettings { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null,
            MaxCharactersInDocument = Limit };
        using (var stream = e.Open()) using (var reader = XmlReader.Create(stream, cfg))
            return XElement.Load(reader, LoadOptions.PreserveWhitespace);
    }
    static string RichText(XElement e, XNamespace ns) {
        return string.Concat(e.Descendants(ns+"t").Select(n=>n.Value));
    }
    static void Office(ZipArchive zip, bool word, string sheetName) {
        if (word) {
            var doc=Part(zip,"word/document.xml"); var ns=doc.Name.Namespace;
            foreach(var p in doc.Descendants(ns+"p"))
                Console.WriteLine(string.Concat(p.Descendants().Where(n=>n.Name==ns+"t" || n.Name==ns+"tab" || n.Name==ns+"br")
                    .Select(n=>n.Name==ns+"t"?n.Value:n.Name==ns+"tab"?"\t":"\n")));
            return;
        }
        var book=Part(zip,"xl/workbook.xml"); var x=book.Name.Namespace;
        var sheets=book.Descendants(x+"sheet");
        var sheet=sheetName==null?sheets.FirstOrDefault():sheets.FirstOrDefault(n=>(string)n.Attribute("name")==sheetName);
        Require(sheet!=null,"worksheet not found");
        string id=sheet.Attributes().First(a=>a.Name.LocalName=="id").Value;
        var rel=Part(zip,"xl/_rels/workbook.xml.rels").Elements().Single(n=>(string)n.Attribute("Id")==id);
        Require(((string)rel.Attribute("Type")??"").EndsWith("/worksheet") && (string)rel.Attribute("TargetMode")!="External","expected internal worksheet");
        var target=new Uri(new Uri("file:///xl/workbook.xml"),(string)rel.Attribute("Target"));
        Require(target.IsFile && target.Host=="","invalid worksheet path");
        string[] shared=zip.GetEntry("xl/sharedStrings.xml")==null?new string[0]:
            Part(zip,"xl/sharedStrings.xml").Elements(x+"si").Select(n=>RichText(n,x)).ToArray();
        var grid=Part(zip,Uri.UnescapeDataString(target.AbsolutePath.TrimStart('/'))).Element(x+"sheetData");
        Require(grid!=null,"worksheet data missing");
        foreach(var row in grid.Elements(x+"row")) {
            var cells=new List<string>();
            foreach(var c in row.Elements(x+"c")) {
                string address=(string)c.Attribute("r"); int col=0;
                if(address!=null) foreach(char ch in address.TakeWhile(ch=>ch>='A' && ch<='Z')) col=checked(col*26+ch-'A'+1);
                if(address==null) col=cells.Count+1;
                Require(col>cells.Count && col<=16384,"invalid column reference");
                while(cells.Count<col-1) cells.Add("");
                string value=(string)c.Element(x+"v")??"", type=(string)c.Attribute("t");
                if(type=="s") value=shared[int.Parse(value,CultureInfo.InvariantCulture)];
                if(type=="inlineStr") value=RichText(c,x);
                cells.Add(value);
            }
            Row(cells);
        }
    }
    static void SortCsv(string file,string key) {
        using(var csv=new TextFieldParser(file,Encoding.UTF8,true)) {
            csv.SetDelimiters(","); csv.HasFieldsEnclosedInQuotes=true; csv.TrimWhiteSpace=false;
            var header=csv.ReadFields(); Require(header!=null && header.Count(x=>x==key)==1,"expected one matching CSV header");
            int column=Array.IndexOf(header,key);
            var rows=new List<KeyValuePair<decimal,string[]>>();
            while(!csv.EndOfData) {
                var fields=csv.ReadFields(); decimal value;
                Require(fields.Length==header.Length,"wrong CSV column count");
                Require(decimal.TryParse(fields[column],NumberStyles.Float,CultureInfo.InvariantCulture,out value),"expected a numeric sort key");
                Require(rows.Count<200000,"CSV row limit exceeded");
                rows.Add(new KeyValuePair<decimal,string[]>(value,fields));
            }
            Row(header); foreach(var item in rows.OrderBy(r=>r.Key)) Row(item.Value);
        }
    }
    static long Integer(object value) {
        Require(value is int || value is long,"expected integer");
        return Convert.ToInt64(value);
    }
    static void Tensors(BinaryReader r,string selected=null) {
        long n=r.ReadInt64(); Require(n>=2 && n<=8*1024*1024 && n<=r.BaseStream.Length-8,"invalid tensor header size");
        var bytes=r.ReadBytes((int)n); Require(bytes[0]==123,"expected tensor header object");
        var json=new JavaScriptSerializer{MaxJsonLength=8*1024*1024,RecursionLimit=32};
        var header=json.Deserialize<Dictionary<string,object>>(new UTF8Encoding(false,true).GetString(bytes));
        long length=r.BaseStream.Length-8-n;
        if(selected==null) Row(new[]{"name","dtype","shape","start","end"});
        foreach(var kv in header.Where(k=>k.Key!="__metadata__")) {
            if(selected!=null && kv.Key!=selected)continue;
            var t=(Dictionary<string,object>)kv.Value;
            var dims=((IList)t["shape"]).Cast<object>().Select(Integer).ToArray();
            var offsets=((IList)t["data_offsets"]).Cast<object>().Select(Integer).ToArray();
            Require(dims.All(v=>v>=0) && offsets.Length==2 && offsets[0]>=0 && offsets[1]>=offsets[0] && offsets[1]<=length,"invalid tensor range");
            string dtype=(string)t["dtype"];
            if(selected==null){Row(new[]{kv.Key,dtype,string.Join("x",dims),offsets[0].ToString(),offsets[1].ToString()});continue;}
            int width;
            switch(dtype){
                case "I8":case "U8": width=1;break;
                case "I16":case "U16":width=2;break;
                case "I32":case "U32":case "F32":width=4;break;
                case "I64":case "U64":case "F64":width=8;break;
                default:throw new InvalidDataException("value export does not support "+dtype);
            }
            long count=dims.Contains(0L)?0:dims.Aggregate(1L,(product,dim)=>checked(product*dim));
            Require(count<=65536 && count*width==offsets[1]-offsets[0],"tensor size mismatch or more than 65536 values");
            r.BaseStream.Position=8+n+offsets[0];
            Row(new[]{"index","value"});
            for(int i=0;i<count;i++){
                object value;
                switch(dtype){
                    case "I8":value=r.ReadSByte();break; case "U8":value=r.ReadByte();break;
                    case "I16":value=r.ReadInt16();break; case "U16":value=r.ReadUInt16();break;
                    case "I32":value=r.ReadInt32();break; case "U32":value=r.ReadUInt32();break;
                    case "I64":value=r.ReadInt64();break; case "U64":value=r.ReadUInt64();break;
                    case "F32":value=r.ReadSingle().ToString("R",CultureInfo.InvariantCulture);break;
                    default:value=r.ReadDouble().ToString("R",CultureInfo.InvariantCulture);break;
                }
                Row(new[]{i.ToString(),Convert.ToString(value,CultureInfo.InvariantCulture)});
            }
            return;
        }
        Require(selected==null,"tensor not found");
    }
    static string Four(BinaryReader b){return Encoding.ASCII.GetString(b.ReadBytes(4));}
    static void Wave(BinaryReader b){
        Require(Four(b)=="RIFF","expected RIFF");long end=8L+b.ReadUInt32();
        Require(Four(b)=="WAVE" && end<=b.BaseStream.Length,"invalid WAVE header");
        int channels=0,bits=0; uint hz=0; long data=-1;
        while(b.BaseStream.Position+8<=end){
            string id=Four(b); uint size=b.ReadUInt32();long next=b.BaseStream.Position+size+(size%2);
            Require(next<=end,"invalid WAV chunk");
            if(id=="fmt "){Require(size>=16,"short WAV format");b.ReadUInt16();channels=b.ReadUInt16();hz=b.ReadUInt32();b.ReadUInt32();b.ReadUInt16();bits=b.ReadUInt16();}
            if(id=="data")data=size;
            b.BaseStream.Position=next;
        }
        Require(channels>0 && hz>0 && data>=0,"missing WAV format or samples");
        Console.WriteLine("channels={0}\nsample_rate={1}\nbits_per_sample={2}\ndata_bytes={3}",channels,hz,bits,data);
    }
    static uint U32(BinaryReader r) {
        return ((uint)r.ReadByte()<<24)|((uint)r.ReadByte()<<16)|((uint)r.ReadByte()<<8)|r.ReadByte();
    }
    static ulong U64(BinaryReader r) {return ((ulong)U32(r)<<32)|U32(r);}
    static void Movie(BinaryReader r,long end,bool inMovie){
        bool brand=false;
        while(r.BaseStream.Position<end){
            long start=r.BaseStream.Position;
            Require(end-start>=8,"truncated ISO media box");
            ulong size=U32(r);string type=Four(r);
            if(size==1){Require(end-start>=16,"truncated extended box");size=U64(r);}
            if(size==0)size=(ulong)(end-start);
            Require(size<=(ulong)(end-start) && size>=(ulong)(r.BaseStream.Position-start),"invalid ISO media box");
            long next=start+(long)size;
            if(!inMovie && type=="ftyp"){
                Require(next-r.BaseStream.Position>=8,"short ftyp box");
                Console.WriteLine("major_brand="+Four(r)); brand=true;
            }else if(!inMovie && type=="moov"){
                Movie(r,next,true);
            }else if(inMovie && type=="mvhd"){
                Require(next-r.BaseStream.Position>=4,"short movie header");
                uint version=U32(r)>>24;
                Require(version<=1 && next-r.BaseStream.Position>=(version==0?16:28),"invalid movie header");
                r.BaseStream.Position+=version==0?8:16;
                uint scale=U32(r);ulong duration=version==0?U32(r):U64(r);
                Require(scale!=0,"zero movie timescale");
                if(duration!=(version==0?uint.MaxValue:ulong.MaxValue))
                    Console.WriteLine("duration_seconds="+((decimal)duration/scale).ToString("0.######",CultureInfo.InvariantCulture));
            }
            r.BaseStream.Position=next;
        }
        if(!inMovie)Require(brand,"ISO media brand missing");
    }


    static void Fetch(string url,string dest){
        var uri=new Uri(url); Require(uri.Scheme=="https","expected HTTPS URL");
        Require(!File.Exists(dest),"destination already exists");
        ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
        var request=(HttpWebRequest)WebRequest.Create(uri);request.AllowAutoRedirect=false;request.Timeout=15000;request.ReadWriteTimeout=15000;
        string temp=Path.Combine(Path.GetDirectoryName(Path.GetFullPath(dest)),Guid.NewGuid()+".tmp");
        try{
            using(var resp=(HttpWebResponse)request.GetResponse()) using(var src=resp.GetResponseStream())
            using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write)){
                Require(resp.StatusCode==HttpStatusCode.OK && resp.ContentLength<=Limit,"expected HTTP 200 and at most 32 MiB");
                byte[] buffer=new byte[65536]; int got;
                while((got=src.Read(buffer,0,buffer.Length))>0){Require(output.Length+got<=Limit,"download limit exceeded"); output.Write(buffer,0,got);}
            }
            File.Move(temp,dest);
        }finally{if(File.Exists(temp))File.Delete(temp);}
    }
    static List<int> IntColumn(string file,string key) {
        Require(new FileInfo(file).Length<=Limit,"input exceeds 32 MiB");
        var column=new List<int>();
        using(var csv=new TextFieldParser(file,Encoding.UTF8,true)){
            csv.SetDelimiters(",");csv.HasFieldsEnclosedInQuotes=true;csv.TrimWhiteSpace=false;
            var header=csv.ReadFields();
            Require(header!=null && header.Count(n=>n==key)==1,"expected one matching column");
            int index=Array.IndexOf(header,key);
            while(!csv.EndOfData){
                var row=csv.ReadFields();int value;
                Require(row.Length==header.Length,"wrong CSV column count");
                Require(int.TryParse(row[index],NumberStyles.Integer,CultureInfo.InvariantCulture,out value),"expected i32 column");
                Require(column.Count<256,"apply supports at most 256 rows");
                column.Add(value);
            }
        }
        Require(column.Count>0,"empty column");
        return column;
    }
    static int Apply(string file,string key,string program) {
        Require(new FileInfo(program).Length<=Limit,"program exceeds 32 MiB");
        var column=IntColumn(file,key);
        string temp=Path.Combine(Path.GetTempPath(),"nux-data-"+Guid.NewGuid()+".nux");
        try{
            using(var output=new StreamWriter(new FileStream(temp,FileMode.CreateNew,FileAccess.Write),new UTF8Encoding(false))){
                output.WriteLine(File.ReadAllText(program));
                output.WriteLine("func main(){ let values:[i32;"+column.Count+"]=["+string.Join(",",column)+"]; analyze(values); }");
            }
            var compiler=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"nux.exe");
            using(var job=System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(compiler,"run \""+temp+"\""){UseShellExecute=false})){
                job.WaitForExit();return job.ExitCode;
            }
        }finally{if(File.Exists(temp)) File.Delete(temp);}
    }

    static void SaveBars(string file,string series){
        System.Drawing.Imaging.ImageFormat format;
        switch(Path.GetExtension(file).ToLowerInvariant()){
            case ".png":format=System.Drawing.Imaging.ImageFormat.Png;break;
            case ".jpg":case ".jpeg":format=System.Drawing.Imaging.ImageFormat.Jpeg;break;
            case ".bmp":format=System.Drawing.Imaging.ImageFormat.Bmp;break;
            default:throw new InvalidDataException("choose a .png, .jpg, .jpeg or .bmp output");
        }
        Require(!File.Exists(file),"destination already exists");
        var cells=series.Split(',');Require(cells.Length<=256,"bar limit is 256");
        var values=new int[cells.Length];
        for(int i=0;i<cells.Length;i++)
            Require(int.TryParse(cells[i],NumberStyles.None,CultureInfo.InvariantCulture,out values[i]),"expected nonnegative i32 bar values");
        int peak=Math.Max(1,values.Max());
        string temp=Path.Combine(Path.GetDirectoryName(Path.GetFullPath(file)),Guid.NewGuid()+".tmp");
        try{
            using(var bitmap=new Bitmap(440,values.Length*24+12)){
                using(var graphics=Graphics.FromImage(bitmap))
                using(var ink=new SolidBrush(Color.FromArgb(8,126,139))){
                    graphics.Clear(Color.White);
                    for(int i=0;i<values.Length;i++){
                        int y=6+i*24;
                        graphics.FillRectangle(ink,6,y,(int)(320L*values[i]/peak),16);
                        graphics.DrawString(values[i].ToString(CultureInfo.InvariantCulture),SystemFonts.DefaultFont,Brushes.Black,336,y);
                    }
                }
                using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write))bitmap.Save(output,format);
            }
            File.Move(temp,file);
        }finally{if(File.Exists(temp))File.Delete(temp);}
    }

    static int Main(string[] args){
        try{
            Console.OutputEncoding=new UTF8Encoding(false);
            if(args.Length==3 && args[0]=="--bar-image"){SaveBars(args[1],args[2]);return 0;}
            if(args.Length==3 && new[]{"--files","--file-info","--columns","--profile","--page","--export-rows"}.Contains(args[0])){
                Survey(args[0],args[1],args[2]);return 0;
            }
            if(args.Length==3 && args[0]=="--column-i32"){
                var values=IntColumn(args[1],args[2]);
                using(var writer=new BinaryWriter(Console.OpenStandardOutput()))
                    foreach(int value in values)writer.Write(value);
                return 0;
            }
            if(args.Length==3 && args[0]=="tensor"){
                using(var r=new BinaryReader(File.OpenRead(args[1])))Tensors(r,args[2]);
                return 0;
            }
            if(args.Length==4 && args[0]=="apply")return Apply(args[1],args[2],args[3]);
            if(args.Length==3 && args[0]=="fetch"){Fetch(args[1],args[2]);return 0;}
            Require(args.Length>=2 && args.Length<=3,"use nux data read FILE [SHEET], sort CSV COLUMN, or fetch HTTPS_URL NEW_FILE");
            string file=args[1],ext=Path.GetExtension(file).ToLowerInvariant();
            if(args[0]=="sort" && args.Length==3){Require(new FileInfo(file).Length<=Limit,"CSV exceeds 32 MiB");SortCsv(file,args[2]);return 0;}
            Require(args[0]=="read" && (args.Length==2 || ext==".xlsx"),"invalid data command");
            using(var stream=File.OpenRead(file)){
                if(ext==".docx" || ext==".xlsx" || ext==".pt" || ext==".pth"){
                    using(var z=new ZipArchive(stream,ZipArchiveMode.Read)){
                        if(ext==".pt" || ext==".pth"){
                            Require(z.Entries.Any(e=>e.FullName=="data.pkl" || e.FullName.EndsWith("/data.pkl")),"expected a ZIP-based PyTorch checkpoint");
                            Row(new[]{"member","bytes"});foreach(var e in z.Entries)Row(new[]{e.FullName,e.Length.ToString()});
                        }else Office(z,ext==".docx",args.Length==3?args[2]:null);
                    }
                }else if(ext==".safetensors"){using(var r=new BinaryReader(stream))Tensors(r);}
                else if(ext==".wav"){using(var r=new BinaryReader(stream))Wave(r);}
                else if(new[]{".jpg",".jpeg",".png",".bmp",".gif",".tif",".tiff"}.Contains(ext)){
                    using(var img=Image.FromStream(stream,false,false))Console.WriteLine("width={0}\nheight={1}\npixel_format={2}",img.Width,img.Height,img.PixelFormat);
                }else if(ext==".mp4" || ext==".mov"){
                    using(var r=new BinaryReader(stream)){
                        Movie(r,stream.Length,false);
                    }
                }else throw new InvalidDataException("unsupported extension: "+ext);
            }
            return 0;
        }catch(Exception e){Console.Error.WriteLine("nux data: "+e.Message);return 1;}
    }
}
