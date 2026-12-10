using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Collections.Generic;
using System.Globalization;

internal static partial class DataHost {
    // Fast path for ordinary rows; quoted records can extend over multiple physical lines.
    static string[] Record(StreamReader input) {
        string line=input.ReadLine();
        if(line==null)return null;
        const int maxRecord=8388608;
        Require(line.Length<=maxRecord,"CSV record exceeds 8 Mi characters");
        if(line.IndexOf('"')<0)return line.Split(',');
        var fields=new List<string>();var field=new StringBuilder();
        bool quoted=false,closed=false;long size=line.Length;
        for(;;){
            for(int i=0;i<line.Length;i++){
                char ch=line[i];
                if(quoted){
                    if(ch!='"'){field.Append(ch);continue;}
                    if(i+1<line.Length && line[i+1]=='"'){field.Append('"');i++;}
                    else{quoted=false;closed=true;}
                }else if(ch==','){fields.Add(field.ToString());field.Clear();closed=false;}
                else if(ch=='"' && !closed && field.Length==0)quoted=true;
                else {Require(!closed && ch!='"',"malformed CSV quoting");field.Append(ch);}
            }
            if(!quoted){fields.Add(field.ToString());return fields.ToArray();}
            line=input.ReadLine();Require(line!=null,"unterminated quoted CSV field");
            size+=1L+line.Length;Require(size<=maxRecord,"CSV record exceeds 8 Mi characters");field.Append('\n');
        }
    }
    sealed class ColumnMeasure {
        public long Missing,Numeric,Text;
        double min,max,scale,mean,m2;
        public void Add(string s,string marker,bool numericMarker,decimal sentinel){
            if(s.Length==0 || s==marker){Missing++;return;}
            double x;
            if(!double.TryParse(s,NumberStyles.Float,CultureInfo.InvariantCulture,out x) || double.IsInfinity(x) || double.IsNaN(x)){Text++;return;}
            decimal equivalent;
            if(numericMarker && x==(double)sentinel && decimal.TryParse(s,NumberStyles.Float,CultureInfo.InvariantCulture,out equivalent) && equivalent==sentinel){Missing++;return;}
            if(Numeric==0){min=x;max=x;}else{if(x<min)min=x;if(x>max)max=x;}
            Numeric++;
            double magnitude=Math.Abs(x);
            if(magnitude>scale){double ratio=scale/magnitude;mean*=ratio;m2*=ratio*ratio;scale=magnitude;}
            double normalized=scale==0?0:x/scale, delta=normalized-mean;
            mean+=delta/Numeric;m2+=delta*(normalized-mean);
        }
        static string Format(double x){return x.ToString("R",CultureInfo.InvariantCulture);}
        public void Report(int index,string name,long rows){
            var values=new[]{index.ToString(),name,rows.ToString(),Missing.ToString(),Numeric.ToString(),Text.ToString(),"","","",""};
            if(Numeric>0){
                values[6]=Format(min);values[7]=Format(max);
                values[8]=Format(Math.Max(-1,Math.Min(1,mean))*scale);
                values[9]=Format(Math.Sqrt(Math.Max(0,Math.Min(1,m2/Numeric)))*scale);
            }
            Row(values);
        }
    }
    static void ExportRows(string source,string destination){
        Require(!File.Exists(destination),"destination already exists");
        string temp=Path.Combine(Path.GetDirectoryName(Path.GetFullPath(destination)),Guid.NewGuid()+".tmp");
        try{
            using(var input=new StreamReader(source,new UTF8Encoding(false,true),true,65536))
            using(var output=new StreamWriter(new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None),new UTF8Encoding(false))){
                string[] header=Record(input);Require(header!=null,"CSV is empty");
                output.WriteLine(string.Join(",",header.Select(Csv)));
                long row=0;string[] fields;
                while((fields=Record(input))!=null){
                    row++;Require(fields.Length==header.Length,"wrong column count at data row "+row);
                    output.WriteLine(string.Join(",",fields.Select(Csv)));
                }
            }
            File.Move(temp,destination);
        }finally{if(File.Exists(temp))File.Delete(temp);}
    }

    static void Survey(string op,string file,string arg){
        if(op=="--export-rows"){ExportRows(file,arg);return;}
        if(op=="--files" || op=="--file-info"){
            Row(new[]{"path","bytes","modified_utc"});
            var paths=op=="--files"?Directory.EnumerateFiles(file).OrderBy(s=>s,StringComparer.Ordinal).AsEnumerable():new[]{file};
            foreach(string path in paths){var f=new FileInfo(path);Row(new[]{f.FullName,f.Length.ToString(),f.LastWriteTimeUtc.ToString("o")});}
            return;
        }
        using(var input=new StreamReader(file,new UTF8Encoding(false,true),true,65536)){
            var names=Record(input);Require(names!=null,"CSV is empty");
            if(op=="--columns"){
                Row(new[]{"index","name"});for(int i=0;i<names.Length;i++)Row(new[]{i.ToString(),names[i]});return;
            }
            long first=0,count=0;bool page=op=="--page";
            if(page){
                var parts=arg.Split(',');Require(parts.Length==2 && long.TryParse(parts[0],NumberStyles.None,CultureInfo.InvariantCulture,out first) &&
                    long.TryParse(parts[1],NumberStyles.None,CultureInfo.InvariantCulture,out count) && count<=10000,"invalid CSV page");
                Row(names);
            }
            var stats=page?null:names.Select(x=>new ColumnMeasure()).ToArray();
            decimal sentinel;bool numericMarker=decimal.TryParse(arg,NumberStyles.Float,CultureInfo.InvariantCulture,out sentinel);
            long rows=0;string[] fields;
            while((!page || (count>0 && (rows<first || rows-first<count))) && (fields=Record(input))!=null){
                rows++;Require(fields.Length==names.Length,"wrong column count at data row "+rows);
                if(page){if(rows>first)Row(fields);}
                else for(int i=0;i<fields.Length;i++)stats[i].Add(fields[i],arg,numericMarker,sentinel);
            }
            if(!page){
                Row(new[]{"index","column","rows","missing","numeric","text","min","max","mean","population_sd"});
                for(int i=0;i<names.Length;i++)stats[i].Report(i,names[i],rows);
            }
        }
    }
}
