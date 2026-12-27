using Avalonia;
using Avalonia.Controls;
using Avalonia.Media;
using Avalonia.Threading;
using System;
using System.IO;
using System.Diagnostics;
using System.Threading.Tasks;
using System.Text;
using System.Security.Cryptography;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using TrRebootTools.Shared;
using TrRebootTools.Shared.Cdc;
namespace TrRebootTools.HookTool;

internal sealed class Panel : Window {
    static readonly string root=AppContext.BaseDirectory;
    static readonly string log=Path.Combine(root,"ASJM.log"),settings=Path.Combine(root,"ASJM.ini");
    static readonly string game=Path.GetFullPath(Path.Combine(root,"..","SOTTR.exe"));
    const string build="79F1E5BB9EADF7D78BB054749EBDFF2F0B6A36462CCD54D32DE6A58BD093D5E4";
    static readonly string[] variants={"Barefoot","Low","High"};
    static readonly string[] heights={"Barefoot","20 mm platform  /  110 mm heel","50 mm platform  /  160 mm heel"};
    internal static string HookName { get; private set; } = "";
    static readonly string[] soundHashes={"","32444AF7EE1459C3DCD7E6E2CC0EA9A54E0C3829D297253A6720E264C67A6DEF","C3ACB0DAA8FBB8DF8B2FCD757346D15E89351770F2DE0062886F7E79A982E1C1"};
    const int bankSize=60586042;
    const string bankHash="007604D07BBDFD34B01C6DC28D45BC96F038D405CE258EC0EF00129E2C763DDF";
    static string? bankToken;
    static string bankStatus="";
    static bool bankBroken;
    static bool bankBytes(FileStream f,int offset){
        if(offset<0||offset>f.Length-bankSize)return false;
        f.Position=offset;
        using var hash=IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        var buf=new byte[65536];
        for(int remaining=bankSize;remaining>0;){
            int count=Math.Min(buf.Length,remaining);
            f.ReadExactly(buf,0,count);
            hash.AppendData(buf,0,count);
            remaining-=count;
        }
        return Convert.ToHexString(hash.GetHashAndReset())==bankHash;
    }
    static void scanBank(){
        bankToken=null;bankBroken=false;
        bankStatus="Heel sounds optional · Enable the bank in Mod Manager or put its PCM in the ASJM folder, then refresh.";
        bool disabled=false;
        foreach(string path in Directory.EnumerateFiles(root,"*.pcm").OrderByDescending(p=>Path.GetFileName(p).Equals("ASJM-Heel-Sounds.pcm",StringComparison.OrdinalIgnoreCase))){
            bool expected=Path.GetFileName(path).Equals("ASJM-Heel-Sounds.pcm",StringComparison.OrdinalIgnoreCase);
            try{
                using var f=File.OpenRead(path);
                if(f.Length==bankSize&&bankBytes(f,0)){
                    bankToken="0|"+Path.GetFileName(path);bankStatus="Heel sounds · ASJM folder";bankBroken=false;return;
                }
            }catch(Exception e)when(e is IOException or UnauthorizedAccessException){}
            bankBroken|=expected;
        }
        foreach(string marker in Directory.EnumerateFiles(modDir,"bigfile._mod.*.000.000.nfo*")){
            bool off=marker.EndsWith(".nfo.disabled",StringComparison.OrdinalIgnoreCase);
            if(!off&&!marker.EndsWith(".nfo",StringComparison.OrdinalIgnoreCase))continue;
            var path=Path.ChangeExtension(off?marker[..^9]:marker,".tiger");
            try{
                if(!File.Exists(path))continue;
                using var f=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete);
                var h=readBlock(f,0,56,56);
                int count=num(h,12),id=num(h,16);
                if(num(h,0)!=0x53464154||num(h,4)!=5||id<1||id>255||count<1||count>8192||num(h,20)!=0)continue;
                var tab=readBlock(f,56,count*32,262144);
                for(int j=0;j<tab.Length;j+=32){
                    if(tab[j+26]!=id||tab[j+27]!=0||BitConverter.ToUInt16(tab,j+24)!=0)continue;
                    bool known=BitConverter.ToUInt64(tab,j)==0x6ad2cfe104d0903bUL;
                    int offset=num(tab,j+28);
                    if(num(tab,j+16)==bankSize&&num(tab,j+20)==0&&offset>=56+count*32&&bankBytes(f,offset)){
                        if(off){disabled=true;break;}
                        bankToken=offset.ToString(CultureInfo.InvariantCulture)+"|"+Path.GetFileName(path);
                        bankStatus="Heel sounds · Mod Manager";bankBroken=false;return;
                    }
                    if(known&&!off)bankBroken=true;
                }
            }catch(Exception e)when(e is IOException or UnauthorizedAccessException or InvalidDataException){continue;}
        }
        if(bankBroken)bankStatus="Heel sound bank mismatch. Reinstall the matching bank or remove the invalid copy.";
        else if(disabled)bankStatus="Heel sound bank installed but disabled. Enable it in Mod Manager and refresh.";
    }
    // MM can be extracted under its unmodified Nexus download name.
    static string managerPath(){
        var opts=new EnumerationOptions{RecurseSubdirectories=true,MaxRecursionDepth=2,
            AttributesToSkip=FileAttributes.ReparsePoint,IgnoreInaccessible=true};
        foreach(string exe in Directory.EnumerateFiles(modDir,"TrRebootTools.ModManager.exe",opts)){
            string dll=Path.ChangeExtension(exe,".dll");
            try{
                if(File.Exists(dll)&&digest(exe)=="34F0976BB4E98FB7A8C4C8C6E4267C17E1468790986BEFB2ABAD76430ADDB77D"&&
                    digest(dll)=="45E0621DD20B93F5FB447652248C43EA955F89F31F4D447B179CE69BE0FF54E5")return exe;
            }catch(Exception e)when(e is IOException or UnauthorizedAccessException){}
        }
        throw new Exception("Apply these choices directly in Mod Manager, or extract Mod Manager 1.13.0 into the game folder or one of its first two subfolders.");
    }

    static string chosenPlugin(int selected){
        if(selected>0){scanBank();if(bankBroken)throw new Exception(bankStatus);}
        bool audio=selected>0&&bankToken!=null;
        string name=(audio?"ASJM-Sound-":"ASJM-")+variants[selected]+".dll";
        string file=Path.Combine(root,name);
        if(!File.Exists(file)||digest(file)!=(audio?soundHashes:hashes)[selected])
            throw new Exception("Missing or changed ASJM plug-in. Check "+name);
        return name;
    }
    static readonly string[] hashes={"756A17B95AB5425D1319170885B49357FEAD7EB41D2FC6F37046DB0E5CEE4E19","E90BD709F0A3DE57BD5427E826D59A3DE773FE935A49CAF9D4022C678DC86A56","27177F1AB5381DB1F15BB9C4F78FB7FD2BAB9C0BE21735D7F4FC115219BFD02F"};
    // Stable IDs for the shipped outfits, independent of mod title, date,
    // compression, archive ID and priority. Both resources must belong to this mod.
    static readonly string[][] outfitIds={
        new[]{"0E534D1427E65F4E396A0AC5E8E48AFF059F7BAEEB99A702372DD20400B52CE9","F804AAED4ED864A1EFDC61F0B589D7BA312CEEC20AC21A8C7B76A2309D6B81A2"},
        new[]{"A6BD9648BD55DF2B866CACBB875B312EF606B593A3EC968D7A105E8F2247B496","49DA223084085598A786C7FE407458DD2890C4CEC5F9D6ADEEAF27A8F18F0FCC"},
        new[]{"1B4A283A3156082A2A1CB0AE3511D9916FA05E99200BF8333337F7F0B1093EBE","D1522A028882DDA5F0B72BEE36177CF25BED2F29D9A857A697E698EF108DC574"}
    };
    static int identifyOutfit(string tiger){
        using var f=new FileStream(tiger,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete);
        byte[] h=readBlock(f,0,56,56);
        int count=num(h,12),id=num(h,16);
        if(num(h,0)!=0x53464154||num(h,4)!=5||id<1||id>255||count<2||count>8192||num(h,20)!=0)return -1;
        byte[] tab=readBlock(f,56,32*count,262144);
        int found=-1,mask=0;
        for(int j=0;j<tab.Length;j+=32){
            int probe=BitConverter.ToUInt64(tab,j) switch{
                0xd0c40cd6b45b5e93UL=>0,
                0x97c33b0ff7a9a0e1UL=>1,
                _=>-1
            };
            if(probe<0||(mask&(1<<probe))!=0||tab[j+26]!=id||tab[j+27]!=0||BitConverter.ToUInt16(tab,j+24)!=0)continue;
            int length=num(tab,j+20);if(length==0)length=num(tab,j+16);
            var b=decodeBlock(readBlock(f,num(tab,j+28),length,8388608),8388608);
            if(b.Length<40||num(b,0)!=23)continue;
            int n=num(b,24),inc=num(b,4),dep=num(b,8);
            if(n<1||inc<0||dep<0||40L+48L*n+inc+dep>b.Length)continue;
            for(int a=0;a<n;a++){
                int t=40+24*a,loc=t+24*n+inc+dep;
                if(num(b,t+12)!=(probe==0?321713:321421)||b[loc+10]!=id||
                    b[loc+11]!=0||BitConverter.ToUInt16(b,loc+8)!=0)continue;
                long size=(long)num(b,t)+(num(b,t+8)>>>8);
                if(size!=1774656&&size!=2722464)continue;
                var raw=decodeBlock(readBlock(f,num(b,loc+12),num(b,loc+16),4194304),(int)size);
                if(raw.Length!=size)return -1;
                string hash=Convert.ToHexString(SHA256.HashData(raw));
                int which=Array.FindIndex(outfitIds,pair=>pair[probe]==hash);
                if(which<0||(found>=0&&found!=which))return -1;
                mask|=1<<probe;found=which;
                if(mask==3)return found;
                break;
            }
        }
        return -1;
    }
    static string outfitMarker="";
    static int footwear(){
        int selected=-1;
        string marker="";
        outfitMarker="";
        bool incomplete=false;
        try{
            foreach(string file in Directory.EnumerateFiles(modDir,"bigfile._mod.*.000.000.nfo")){
                string name=Path.GetFileName(file);
                if(name.Equals("bigfile._mod._load_order.000.000.nfo",StringComparison.OrdinalIgnoreCase))continue;
                // A recognizable title can provide a repair hint, never authorize a plug-in.
                bool hint=System.Text.RegularExpressions.Regex.IsMatch(name,@"\Abigfile\._mod\.asjm[-_](?:heels[-_])?(?:barefoot|low|high)(?:[-_.])",
                    System.Text.RegularExpressions.RegexOptions.IgnoreCase|System.Text.RegularExpressions.RegexOptions.CultureInvariant);
                try{
                    string tiger=Path.ChangeExtension(file,".tiger");
                    if(!File.Exists(tiger)){incomplete|=hint;continue;}
                    int i=identifyOutfit(tiger);
                    if(i<0){incomplete|=hint;continue;}
                    if(selected>=0)return -2;
                    marker=name;
                    selected=i;
                }catch(Exception e)when(e is IOException or UnauthorizedAccessException or InvalidDataException or ArgumentException or OverflowException){
                    incomplete|=hint;
                }
            }
        }catch(Exception e)when(e is IOException or UnauthorizedAccessException){return -4;}
        if(incomplete)return -3;
        outfitMarker=marker;
        return selected;
    }
    static string outfitToken(int selected){
        if(selected<0||selected>=variants.Length||outfitMarker.Length==0)throw new Exception("Refresh mods before launching.");
        return selected.ToString(CultureInfo.InvariantCulture)+"|"+outfitMarker;
    }
    static string shoeLabel(int index)=>index switch{
        >=0=>heights[index],
        -2=>"Multiple ASJM outfits enabled. Keep only one and refresh mods.",
        -3=>"Cannot verify the ASJM outfit. Reinstall its public ZIP with Mod Manager 1.13.0 and refresh mods.",
        -4=>"Cannot read the game folder. Check folder access and refresh mods.",
        _=>"Enable one ASJM outfit in Mod Manager, then refresh mods."
    };
    int installedOutfit=-1;
    string idleState()=>installedOutfit<0?shoeLabel(installedOutfit):
        harnessConflict?"Disable the original Leather Harness and refresh mods.":
        oldExtras?"Disable old ASJM extras and refresh mods.":"Ready to launch";

    static string digest(string path){using var stream=File.OpenRead(path);return Convert.ToHexString(SHA256.HashData(stream));}
    readonly DispatcherTimer timer=new(){Interval=TimeSpan.FromSeconds(1)};
    readonly TextBlock state=new(){FontSize=17,TextWrapping=TextWrapping.Wrap,Foreground=Brush.Parse("#88E6CD")};
    readonly TextBlock info=new(){FontSize=13,TextWrapping=TextWrapping.Wrap,Foreground=Brush.Parse("#C6D5DB")};
    readonly StackPanel stack=new(){Margin=new Thickness(22),Spacing=9};

    static readonly string appid=Path.Combine(Path.GetDirectoryName(game)!,"steam_appid.txt");
    bool createdId;
    void releaseId(){
        idTimer.Stop();if(!createdId)return;
        try{
            if(File.Exists(appid)&&File.ReadAllText(appid)=="750920")File.Delete(appid);
            createdId=false;
        }catch(IOException){}catch(UnauthorizedAccessException){}
    }
    void prepareSteam(){
        if(Process.GetProcessesByName("steam").Length==0)throw new Exception("Please start Steam and sign in before running ASJM.");
        if(File.Exists(appid)){
            if(File.ReadAllText(appid).Trim()!="750920")throw new Exception("The existing Steam App ID doesn't match SOTTR.");
            return;
        }
        using(var id=new FileStream(appid,FileMode.CreateNew,FileAccess.Write,FileShare.Read)){
            id.Write(Encoding.ASCII.GetBytes("750920"));
        }
        createdId=true;
        idTimer.Start();
    }
    readonly Dictionary<string,Slider> sliders=new();
    GameProcess? session;
    string last="";
    bool busy, closed, cleaning;
    readonly Button launch=new(){Content="Launch SOTTR",FontSize=15,Padding=new Thickness(16,9),Background=Brush.Parse("#89E4CB"),Foreground=Brush.Parse("#112C2C")};
    static bool gameOpen()=>Process.GetProcessesByName("SOTTR").Length>0;
    static bool managerOpen()=>Process.GetProcessesByName("TrRebootTools.ModManager").Length>0;
    void canStart(){launch.IsEnabled=installedOutfit>=0&&!harnessConflict&&!oldExtras&&!busy&&!cleaning&&!closed&&session==null&&!gameOpen();}
    readonly DispatcherTimer idTimer=new(){Interval=TimeSpan.FromSeconds(60)};
    Action? showMods;
    static TextBlock text(string s,int size=14)=>new(){Text=s,FontSize=size,TextWrapping=TextWrapping.Wrap,Foreground=Brush.Parse("#EDF4F5")};
    static string modDir=>Path.GetDirectoryName(game)!;
    static string pending=>Path.Combine(root,"OriginalsNextSession.txt");
    // Read-only SOTTR 1.13 mod detection. Match installed content, not its priority or ZIP name.
    static readonly string[] labelsMod={"Legend Makeup","Female Animations","Leather Harness"};
    static readonly string[] pagesMod={"563","570","567"};
    static readonly string[] mods={"","",""};
    static readonly string[] filesMod={"","",""};
    static readonly string[] statusMod={"","",""};
    static bool harnessConflict,oldExtras;
    static bool present(int i)=>filesMod[i]!="" && (File.Exists(filesMod[i])||File.Exists(filesMod[i]+".disabled"));
    static bool active(int i)=>present(i)&&File.Exists(filesMod[i]);
    static bool fitted()=>present(2)&&!harnessConflict&&!active(2);
    static string currentChoices()=>(active(0)?"1":"0")+(active(1)?"1":"0");
    static string stamp()=>string.Join("|",mods)+"|"+currentChoices()+"|"+harnessConflict+"|"+oldExtras;
    static readonly Dictionary<int,(int owner,int size,string sha)> samples=new(){
        [30171]=(0,2796244,"4D5C46C6A0A20655B1EABD9F4B8399DE02D523593440BD2A2BC54EF2EA93279F"),
        [30175]=(0,1398156,"BF570492FF08EFC363B5EFA2B78F35682B5D7AEEFB33261B7889C56EDA55693C"),
        [30178]=(0,1398156,"FFB6AE80E93BBDB2B377F3297B4F4F77F422B271AD0503C591392A29EBC105B4"),
        [14961]=(1,12204,"12E8894C915869404320BBA762055443D64A20511434BA419632CAF7A4217D67"),
        [14892]=(1,13952,"D56B7DD95BB0011F54264419427DA5580FCCB19B6F5DF1D46AF3316224728819"),
        [15508]=(1,11912,"FDCBC9A595EDED95B97299523CD6EDD6631EA787999F69F4CFDE8365D28B264E"),
        [321713]=(2,1205920,"EEFFE7C3320F7B400DFDE3C6D46FF5994F14926FBADF5D84B46DAC4E92733AA5"),
        [321889]=(2,2812832,"1477E427FE989A3E902FFFFF199EF137B9B2F6E98E4B91BA913F6917046A0EBF")
    };
    static int num(byte[] b,int off)=>System.Buffers.Binary.BinaryPrimitives.ReadInt32LittleEndian(b.AsSpan(off,4));
    static byte[] readBlock(FileStream f,long off,int len,int limit){
        if(off<0||len<1||len>limit||off>f.Length-len)throw new InvalidDataException();
        var b=new byte[len];f.Position=off;f.ReadExactly(b);return b;
    }
    static byte[] decodeBlock(byte[] b,int limit){
        if(b.Length<16||num(b,0)!=0x4d524443)return b;
        int count=num(b,8);
        if(count<1||count>256||16+count*8>b.Length)throw new InvalidDataException();
        int p=(16+count*8+15)&~15;
        using var output=new MemoryStream();
        for(int j=0;j<count;j++){
            int info=num(b,16+j*8),size=info>>>8,len=num(b,20+j*8);
            if(size<1||size>262144||len<1||len>262160||p>b.Length-len||output.Length+size>limit)throw new InvalidDataException();
            if((info&255)==1&&size==len)output.Write(b,p,len);
            else if((info&255)==2&&len>6){
                using var packed=new MemoryStream(b,p+2,len-2,false);
                using var def=new System.IO.Compression.DeflateStream(packed,System.IO.Compression.CompressionMode.Decompress);
                byte[] bytes=new byte[size];def.ReadExactly(bytes);output.Write(bytes);
            }else throw new InvalidDataException();
            p=(p+len+15)&~15;
        }
        return output.ToArray();
    }
    static int identify(string path){
        using var f=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete);
        byte[] h=readBlock(f,0,56,56);int cnt=num(h,12),id=num(h,16);
        if(num(h,0)!=0x53464154||num(h,4)!=5||id<1||id>255||cnt<1||cnt>8192||num(h,20)!=0)return -1;
        byte[] tab=readBlock(f,56,32*cnt,262144);
        HashSet<int> hits=new();
        bool boots=false;
        for(int j=0;j<tab.Length;j+=32){
            var key=BitConverter.ToUInt64(tab,j);
            if(key!=0x7f5e05f31895e2UL&&key!=0x4ec6ff2b175ad6dUL&&key!=0xd0c40cd6b45b5e93UL&&key!=0xd9f5694673efd16bUL)continue;
            if(tab[j+26]!=id||tab[j+27]!=0||BitConverter.ToUInt16(tab,j+24)!=0)continue;
            int length=num(tab,j+20);if(length==0)length=num(tab,j+16);
            var b=decodeBlock(readBlock(f,num(tab,j+28),length,8388608),8388608);
            if(b.Length<40||num(b,0)!=23)continue;
            int n=num(b,24),inc=num(b,4),dep=num(b,8);
            if(n<1||inc<0||dep<0||40L+48L*n+inc+dep>b.Length)continue;
            for(int a=0;a<n;a++){
                int t=40+24*a,k=num(b,t+12),loc=t+24*n+inc+dep;
                if(!samples.TryGetValue(k,out var probe)||hits.Contains(k)||b[loc+10]!=id||b[loc+11]!=0||BitConverter.ToUInt16(b,loc+8)!=0)continue;
                long resourceSize=(long)num(b,t)+(num(b,t+8)>>>8);
                bool bootsModel=k==321713&&resourceSize==2152352;
                if(bootsModel)probe=(2,2152352,"164AFAAE1E5CD4B19526ACB78F9704D00C13BCE17B41BFE295053F65B436D7FA");
                if(resourceSize!=probe.size)continue;
                var raw=decodeBlock(readBlock(f,num(b,loc+12),num(b,loc+16),4194304),probe.size);
                if(raw.Length==probe.size&&Convert.ToHexString(SHA256.HashData(raw))==probe.sha){hits.Add(k);if(bootsModel)boots=true;}
            }
        }
        for(int i=0;i<3;i++)if(samples.Where(x=>x.Value.owner==i).All(x=>hits.Contains(x.Key)))return i==2&&boots?3:i;
        return -1;
    }
    static void scanMods(){
        scanBank();
        Array.Fill(mods,"");Array.Fill(filesMod,"");Array.Fill(statusMod,"Original required");
        harnessConflict=oldExtras=false;
        var counts=new int[3];
        foreach(string file in Directory.EnumerateFiles(modDir,"bigfile._mod.*.000.000.nfo*")){
            try{
                bool off=file.EndsWith(".nfo.disabled",StringComparison.OrdinalIgnoreCase);
                if(!off&&!file.EndsWith(".nfo",StringComparison.OrdinalIgnoreCase))continue;
                string marker=off?file[..^9]:file;
                if(new FileInfo(file).Length>65536)continue;
                string name=File.ReadLines(file).FirstOrDefault(s=>s.StartsWith("custom mod:",StringComparison.Ordinal))?[11..].Trim()??"";
                if(name.Length==0||name.Length>240||name.Any(char.IsControl)||name.StartsWith("Load order (",StringComparison.OrdinalIgnoreCase))continue;
                if(name.Equals("ASJM Legend Makeup",StringComparison.OrdinalIgnoreCase)||name.Equals("ASJM Female Animations",StringComparison.OrdinalIgnoreCase)){
                    if(!off)oldExtras=true;
                    continue;
                }
                string tiger=Path.ChangeExtension(marker,".tiger");
                if(!File.Exists(tiger))continue;
                int i=identify(tiger);
                if(i<0)continue;
                string edition=i==3?"Boots":"Barefoot";
                if(i==3)i=2;
                if(i==2&&!off)harnessConflict=true;
                if(++counts[i]>1){
                    mods[i]=filesMod[i]="";statusMod[i]="Duplicate originals · keep one copy";continue;
                }
                mods[i]=name;filesMod[i]=marker;
                statusMod[i]=i==2?edition+(off?" · Ready · use the Footwear tab":" · Disable the original in Mod Manager, then refresh"):(off?"Installed · off":"Installed · on");
            }catch(Exception e)when(e is IOException or UnauthorizedAccessException or InvalidDataException or ArgumentException or OverflowException){continue;}
        }
    }

    static string choices(){
        string s=File.Exists(pending)?File.ReadAllText(pending).Trim():"";
        if(s is not ("00" or "10" or "01" or "11"))return currentChoices();
        return (present(0)&&s[0]=='1'?"1":"0")+(present(1)&&s[1]=='1'?"1":"0");
    }
    static void queue(string s){
        if(s==currentChoices()){if(File.Exists(pending))File.Delete(pending);return;}
        File.WriteAllText(pending+".new",s);File.Move(pending+".new",pending,true);
    }
    async Task prepareChoices(){
        if(!File.Exists(pending))return;
        string selected=choices(),saved=currentChoices();
        if(saved!=selected){
            if(Process.GetProcessesByName("TrRebootTools.ModManager").Length>0)throw new Exception("Close Mod Manager, then press Apply settings again.");
            string mm=managerPath();
            IsEnabled=false;
            try{
                for(int i=0;i<2;i++){
                    if(selected[i]==saved[i])continue;
                    if(!present(i))throw new Exception("Install "+mods[i]+" through Shadow Mod Manager first.");
                    if(Process.GetProcessesByName("SOTTR").Length>0)throw new Exception("Close the game to change animation or makeup.");
                    state.Text="Applying "+mods[i];
                    var psi=new ProcessStartInfo(mm){WorkingDirectory=Path.GetDirectoryName(mm)!,UseShellExecute=false,CreateNoWindow=true,WindowStyle=ProcessWindowStyle.Hidden};
                    psi.ArgumentList.Add("Shadow");psi.ArgumentList.Add(selected[i]=='1'?"enable":"disable");psi.ArgumentList.Add(mods[i]);
                    using var task=Process.Start(psi)??throw new Exception("Could not open Mod Manager");
                    await task.WaitForExitAsync();
                    if(task.ExitCode!=0||!present(i)||currentChoices()[i]!=selected[i])throw new Exception("Check "+mods[i]+" in Mod Manager. Close Mod Manager, then press Apply settings to retry.");
                }
            }finally{IsEnabled=true;}
        }
        if(currentChoices()!=selected)throw new Exception("Mod state changed. Refresh mods and check the selection.");
        queue(selected);
    }

    public Panel(){
        Title="ASJM 1.1.2   ·   Shadow of the Tomb Raider";Width=720;Height=880;CanResize=true;MinWidth=565;MinHeight=480;
        RequestedThemeVariant=Avalonia.Styling.ThemeVariant.Dark;Background=Brush.Parse("#15242B");Foreground=Brushes.White;
        Content=new ScrollViewer{Content=stack};
        stack.Children.Add(text("SHADOW OF THE TOMB RAIDER      /      ASJM  1.1.2    /    COMPATIBILITY PATCH",12));
        stack.Children.Add(text("Outfits and physics",25));
        var actions=new StackPanel{Orientation=Avalonia.Layout.Orientation.Horizontal,Spacing=10};
        var save=new Button{Name="ApplyButton",Content="Apply settings",Padding=new Thickness(14,10)};
        var reload=new Button{Name="RefreshButton",Content="Refresh mods",Padding=new Thickness(14,10)};
        actions.Children.Add(launch);actions.Children.Add(save);actions.Children.Add(reload);
        stack.Children.Add(actions);
        var help=text("Launch saves all tabs and applies pending mods before opening SOTTR.",13);
        stack.Children.Add(help);stack.Children.Add(state);
        var installed=text("",13);stack.Children.Add(installed);stack.Children.Add(info);
        var conf=new Dictionary<string,int>();
        if(File.Exists(settings))foreach(string raw in File.ReadAllLines(settings)){
            string[] f=raw.Split('=');if(f.Length==2 && int.TryParse(f[1],out int z))conf[f[0]]=z;
        }
        var tabs=new TabControl();
        var regions=new[]{"Chest","Glutes","Thighs","Bowstring"};
        var prefixes=new[]{"","Glute","Thigh","Bow"};
        string[] keys(int i)=>i==3?new[]{"WidthMM","BiasMM","ReleaseMS"}:new[]{"DampingPercent","GainPercent","SoftnessPercent","TravelMM"};
        var pages=new List<TabItem>();
        var enabled=new List<CheckBox>();
        var lighting=new CheckBox{Content="Dynamic groove lighting",IsChecked=conf.GetValueOrDefault("BowLighting",1)==1};
        var ao=new CheckBox{Content="Dynamic contact occlusion",IsChecked=conf.GetValueOrDefault("BowOcclusion",1)==1};
        var paint=new CheckBox{Content="Painted string shadow",IsChecked=conf.GetValueOrDefault("BowPaint",1)==1};
        var gate=new CheckBox{Content="Require a recent bow render update",IsChecked=conf.GetValueOrDefault("BowRenderGate",1)==1};
        var defaults=new Dictionary<string,int>();
        for(int j=0;j<4;j++){
            var keyPrefix=prefixes[j];
            var page=new StackPanel{Spacing=7,Margin=new Thickness(0,8,0,0)};
            var toggle=new CheckBox{Content=j==3?"Enable stowed bowstring contact":"Use ASJM for "+regions[j].ToLowerInvariant(),IsChecked=conf.GetValueOrDefault(keyPrefix+"Enabled",1)==1};
            enabled.Add(toggle);page.Children.Add(toggle);
            void control(string suffix,string title,int lo,int hi,int init,string unit){
                string key=keyPrefix+suffix;
                var label=text("");page.Children.Add(label);
                var slider=new Slider{Minimum=lo,Maximum=hi,Value=conf.GetValueOrDefault(key,init),TickFrequency=1,IsSnapToTickEnabled=true,Height=24};
                sliders.Add(key,slider);defaults[key]=init;page.Children.Add(slider);
                void update()=>label.Text=title+"    "+Math.Round(slider.Value)+unit;
                slider.ValueChanged+=(_,_)=>update();update();
            }
            if(j==3){
                page.Children.Add(lighting);
                var shading=new StackPanel{Orientation=Avalonia.Layout.Orientation.Horizontal,Spacing=12};
                shading.Children.Add(ao);shading.Children.Add(paint);page.Children.Add(shading);page.Children.Add(gate);
                page.Children.Add(text("75 N stiffness     /     13 mm depth limit     /     1 mm clearance",13));
                control("WidthMM","Falloff",3,16,10," mm");
                control("BiasMM","Contact offset",-15,25,0," mm");control("ReleaseMS","Release time",20,180,65," ms");
            }else{
                control("DampingPercent","Damping",0,150,new[]{43,31,33}[j],"%");control("GainPercent","Impulse gain",0,200,new[]{26,35,33}[j],"%");
                control("SoftnessPercent","Softness",40,200,j==2?86:80,"%");control("TravelMM","Travel limit",4,26,26," mm");
            }
            pages.Add(new TabItem{Header=regions[j],Content=page});
        }
        var heels=new CheckBox{Content="Enable heel pose and lift",IsChecked=conf.GetValueOrDefault("HeelzEnabled",1)==1};
        var heelPage=new StackPanel{Spacing=12,Margin=new Thickness(0,10,0,6)};
        var shoeStatus=text("",16);
        heelPage.Children.Add(shoeStatus);
        heelPage.Children.Add(text("Choose one footwear package in Mod Manager while the game is closed. Refresh mods after changing it.",13));
        heelPage.Children.Add(heels);
        var volume=new Slider{Name="HeelVolume",Minimum=-13,Maximum=12,Value=Math.Clamp(conf.GetValueOrDefault("HeelVolumeDB",0),-13,12),TickFrequency=1,IsSnapToTickEnabled=true,Height=24};
        var soundLabel=text("");
        void showLevel()=>soundLabel.Text=bankToken==null?bankStatus:bankStatus+
            (!volume.IsEnabled?" · Enable Low or High with lift":volume.Value< -12?" · Muted":" · Volume "+Math.Round(volume.Value).ToString("+0;-0;0",CultureInfo.InvariantCulture)+" dB");
        heelPage.Children.Add(soundLabel);heelPage.Children.Add(volume);
        void showVolume(){volume.IsEnabled=heels.IsEnabled&&heels.IsChecked==true&&bankToken!=null;showLevel();}
        volume.ValueChanged+=(_,_)=>showLevel();
        heels.IsCheckedChanged+=(_,_)=>showVolume();

        var syncHair=new CheckBox{Content="Move hair anchors with the head",IsChecked=conf.GetValueOrDefault("HeelzHair",1)==1};
        heelPage.Children.Add(syncHair);
        var gearCheck=new CheckBox{Name="HarnessOption",Content="Show leather harness and worn equipment",IsEnabled=fitted(),IsChecked=fitted()&&conf.GetValueOrDefault("HideStowedGear",0)==0};
        var gearHelp=text("",13);
        heelPage.Children.Add(gearCheck);
        heelPage.Children.Add(gearHelp);
        var choicesPage=new StackPanel{Spacing=7,Margin=new Thickness(0,10,0,6)};
        string flags=choices();
        var makeup=new CheckBox{Name="MakeupOption",Content="Legend Makeup",IsChecked=flags[0]=='1',IsEnabled=present(0)};
        var moves=new CheckBox{Name="AnimationOption",Content="Female Animations",IsChecked=flags[1]=='1',IsEnabled=present(1)};
        choicesPage.Children.Add(text("Original mods  /  compatibility",17));
        var summaries=new TextBlock[3];
        for(int k=0;k<3;k++){
            int i=k;
            var row=new Grid{ColumnDefinitions=new ColumnDefinitions("*,Auto")};
            Control item=i==0?makeup:i==1?moves:text("Leather Harness · Barefoot or Boots",15);
            row.Children.Add(item);
            var link=new Button{Content="Nexus #"+pagesMod[i],Padding=new Thickness(12,5)};
            string url="https://www.nexusmods.com/shadowofthetombraider/mods/"+pagesMod[i];
            ToolTip.SetTip(link,url);
            link.Click+=(_,_)=>{
                try{Process.Start(new ProcessStartInfo(url){UseShellExecute=true});}
                catch(Exception){help.Text="Open "+url;}
            };
            Grid.SetColumn(link,1);row.Children.Add(link);choicesPage.Children.Add(row);
            summaries[i]=text("",13);choicesPage.Children.Add(summaries[i]);
        }
        choicesPage.Children.Add(text("Install any of these originals in Mod Manager, then close it and refresh. Keep either Boots or Barefoot installed and disabled so the fitted version can use the Footwear switch. Makeup and animations apply with the game closed.",13));
        var trim=new Slider{Minimum=-15,Maximum=15,Value=conf.GetValueOrDefault("HeelzTrimMM",0),TickFrequency=1,IsSnapToTickEnabled=true,Height=26};
        var trimLabel=text("");
        void showTrim()=>trimLabel.Text="Lift adjustment    "+Math.Round(trim.Value).ToString("+0;-0;0",CultureInfo.InvariantCulture)+" mm";
        showTrim();trim.ValueChanged+=(_,_)=>showTrim();
        heelPage.Children.Add(trimLabel);heelPage.Children.Add(trim);
        heelPage.Children.Add(text("Start at 0 mm. If both shoes float, try −3 mm and apply. This moves the whole figure and leaves game collision unchanged.",13));
        heelPage.Children.Add(text("For flat feet use the Barefoot package. Turning off lift alone leaves the shaped foot on heeled meshes.",13));
        pages.Add(new TabItem{Header="Footwear",Content=heelPage});
        pages.Add(new TabItem{Header="Mods",Content=choicesPage});
        var slotPage=new StackPanel{Spacing=9,Margin=new Thickness(0,10,0,6)};
        string[] slotKeys={"NeckSlot","LeftWristSlot","RightWristSlot","LeftAnkleSlot","RightAnkleSlot"};
        string[] labels={"Neck","Left wrist","Right wrist","Left ankle","Right ankle"};
        string[] neck={"None"};
        string[] wrists={"None","Classic Bind"};
        string[] ankles=wrists;
        string[][] options={neck,wrists,wrists,ankles,ankles};
        int[] first={0,0,0,0,0};
        var selectors=new ComboBox[5];
        slotPage.Children.Add(text("Classic Bind cuffs",17));
        for(int i=0;i<5;i++){
            var rowBox=new Grid{ColumnDefinitions=new ColumnDefinitions("138,*")};
            var label=text(labels[i],15);label.VerticalAlignment=Avalonia.Layout.VerticalAlignment.Center;
            rowBox.Children.Add(label);
            var selected=conf.GetValueOrDefault(slotKeys[i],first[i]);
            var pick=new ComboBox{ItemsSource=options[i],SelectedIndex=selected>=0&&selected<options[i].Length?selected:0,HorizontalAlignment=Avalonia.Layout.HorizontalAlignment.Stretch};
            selectors[i]=pick;if(i==0)continue;Grid.SetColumn(pick,1);rowBox.Children.Add(pick);slotPage.Children.Add(rowBox);
        }
        var pairTools=new StackPanel{Orientation=Avalonia.Layout.Orientation.Horizontal,Spacing=8};
        var mirror=new Button{Content="Copy left to right"};
        var clear=new Button{Content="Clear all"};
        mirror.Click+=(_,_)=>{selectors[2].SelectedIndex=selectors[1].SelectedIndex;selectors[4].SelectedIndex=selectors[3].SelectedIndex;};
        clear.Click+=(_,_)=>{foreach(var pick in selectors)pick.SelectedIndex=0;};
        pairTools.Children.Add(mirror);pairTools.Children.Add(clear);slotPage.Children.Add(pairTools);
        slotPage.Children.Add(text("Press Apply settings to change accessories during play. Slots stay independent of the harness and shoes.",13));
        pages.Add(new TabItem{Header="Slots",Content=slotPage});

        tabs.ItemsSource=pages;tabs.SelectedIndex=4;stack.Children.Add(tabs);
        var reset=new Button{Name="ResetButton",Content="Reset selected region"};stack.Children.Add(reset);
        string baseline=stamp();
        string picked()=>(makeup.IsChecked==true?"1":"0")+(moves.IsChecked==true?"1":"0");
        string describe(string x)=>"Makeup "+(x[0]=='1'?"on":"off")+"   ·   Female Animations "+(x[1]=='1'?"on":"off");
        void displayMods(){
            string actual=currentChoices();
            int which=installedOutfit=footwear();
            installed.Text=shoeLabel(which)+"     ·     "+describe(actual);
            shoeStatus.Text=shoeLabel(which);
            for(int i=0;i<3;i++)summaries[i].Text=statusMod[i];
            gearHelp.Text=fitted()?"Uncheck for the bare outfit. Bows and held items stay visible. Apply during play.":
                "Leather Harness · "+statusMod[2]+". See Mods for Nexus #567.";
            if(harnessConflict)installed.Text+="\nDisable the original Leather Harness in Mod Manager, keep it installed and refresh.";
            if(oldExtras)installed.Text+="\nDisable the old ASJM makeup and animation packs. Use the originals on the Mods tab.";
            heels.IsEnabled=syncHair.IsEnabled=trim.IsEnabled=which>0;showVolume();
            heels.IsVisible=syncHair.IsVisible=trim.IsVisible=trimLabel.IsVisible=which>0;
            if(File.Exists(pending)&&choices()!=actual)installed.Text+="\nQueued        "+describe(choices());
        }
        showMods=displayMods;
        void readMods(){
            bool previouslyReady=gearCheck.IsEnabled;
            scanMods();baseline=stamp();
            gearCheck.IsEnabled=fitted();
            if(!fitted())gearCheck.IsChecked=false;
            else if(!previouslyReady)gearCheck.IsChecked=conf.GetValueOrDefault("HideStowedGear",0)==0;
            string desired=choices();
            makeup.IsEnabled=present(0);moves.IsEnabled=present(1);
            makeup.IsChecked=desired[0]=='1';moves.IsChecked=desired[1]=='1';
            displayMods();
        }
        readMods();
        reload.Click+=(_,_)=>{
            try{readMods();canStart();if(session==null&&!gameOpen()&&!cleaning){state.Text=idleState();info.Text="";}help.Text="Mod status refreshed. Your other edits are unchanged.";}
            catch(Exception e){help.Text=e.Message;}
        };
        void write(){
                string data="[ASJM]\r\n";
                for(int i=0;i<4;i++){
                    string key=prefixes[i];
                    data+=key+"Enabled="+(enabled[i].IsChecked==true?"1":"0")+"\r\n";
                    foreach(string suffix in keys(i))
                        data+=key+suffix+"="+Math.Round(sliders[key+suffix].Value).ToString(CultureInfo.InvariantCulture)+"\r\n";
                }
                data+="BowLighting="+(lighting.IsChecked==true?"1":"0")+"\r\n";
                data+="BowOcclusion="+(ao.IsChecked==true?"1":"0")+"\r\n";
                data+="BowPaint="+(paint.IsChecked==true?"1":"0")+"\r\n";
                data+="BowRenderGate="+(gate.IsChecked==true?"1":"0")+"\r\n";
                data+="HeelzEnabled="+(heels.IsChecked==true?"1":"0")+"\r\n";
                data+="HeelzHair="+(syncHair.IsChecked==true?"1":"0")+"\r\n";
                data+="HideStowedGear="+(fitted()&&gearCheck.IsChecked==true?"0":"1")+"\r\n";
                for(int i=0;i<5;i++)data+=slotKeys[i]+"="+Math.Max(0,selectors[i].SelectedIndex)+"\r\n";
                data+="HeelVolumeDB="+Math.Round(volume.Value).ToString(CultureInfo.InvariantCulture)+"\r\n";
                data+="HeelzTrimMM="+Math.Round(trim.Value).ToString(CultureInfo.InvariantCulture)+"\r\n";
                File.WriteAllText(settings+".new",data,Encoding.ASCII);File.Move(settings+".new",settings,true);
                queue(picked());
        }
        async Task apply(bool start){
            if(busy||closed||cleaning)return;
            busy=true;IsEnabled=false;
            try {
                if(start&&(session!=null||gameOpen()))throw new Exception("SOTTR is already running.");
                scanMods();
                if(footwear()!=installedOutfit){readMods();throw new Exception(installedOutfit<0?shoeLabel(installedOutfit):"Footwear changed. Review the refreshed options and try again.");}
                if(start&&installedOutfit<0)throw new Exception(shoeLabel(installedOutfit));
                if(stamp()!=baseline){readMods();throw new Exception("Installed mods changed. Review the refreshed options and try again.");}
                if(start&&harnessConflict)throw new Exception("Keep Leather Harness installed but disable it in Mod Manager to prevent outfit conflicts. Then refresh.");
                if(start&&oldExtras)throw new Exception("Disable ASJM 1.0 makeup and animation packages, then refresh. Get the originals on the Mods tab.");
                if(start&&managerOpen())throw new Exception("Close Mod Manager before launching, then refresh mods.");
                var originalsBefore=mods.ToArray();
                var expected=picked();
                write();
                if(gameOpen()||session!=null){
                    displayMods();help.Text=File.Exists(pending)?"Live settings saved. Mod changes are queued for the next launch.":"Saved. Allow a second for live settings.";
                    return;
                }
                state.Text="Checking installed mods…";
                await prepareChoices();
                if(closed)return;
                readMods();
                state.Text=idleState();
                help.Text="Settings saved.";
                if(start){
                    if(harnessConflict||oldExtras||!mods.SequenceEqual(originalsBefore)||currentChoices()!=expected)throw new Exception("The original packages changed. Review the refreshed mods before launching.");
                    begin();
                }
            }catch(Exception e){
                if(session==null)state.Text="Waiting for changes";
                help.Text=e.Message;
                if(File.Exists(pending))baseline=stamp();
                displayMods();
            }finally{busy=false;IsEnabled=true;canStart();}
        }
        save.Click+=async (_,_)=>await apply(false);
        launch.Click+=async (_,_)=>await apply(true);
        reset.Click+=(_,_)=>{
            int i=tabs.SelectedIndex;if(i<0)return;
            if(i==6){for(int j=0;j<5;j++)selectors[j].SelectedIndex=first[j];help.Text="Cleared the cuffs. Press Apply settings to save.";return;}
            if(i==5){makeup.IsChecked=false;moves.IsChecked=false;help.Text="Optional mods unchecked. Press Apply settings to confirm.";return;}
            if(i==4){heels.IsChecked=true;syncHair.IsChecked=true;gearCheck.IsChecked=fitted();trim.Value=0;help.Text="Heelz defaults restored. Press Apply settings to save.";return;}
            enabled[i].IsChecked=true;
            if(i==3)lighting.IsChecked=true;
            if(i==3)ao.IsChecked=true;
            if(i==3){paint.IsChecked=true;gate.IsChecked=true;}
            foreach(string suffix in keys(i)){
                string key=prefixes[i]+suffix;sliders[key].Value=defaults[key];
            }
            help.Text=regions[i]+" restored to your preset. Press Apply settings to save.";
        };


        idTimer.Tick+=(_,_)=>releaseId();
        timer.Tick+=(_,_)=>{
            canStart();
            if(session!=null || gameOpen())refresh();
            else if(!busy&&!cleaning&&state.Text=="SOTTR already running"){state.Text=idleState();info.Text="";}
        };
        Loaded+=(_,_)=>{
            canStart();
            state.Text=gameOpen()?"SOTTR already running":idleState();
            info.Text="All five outfits support body physics, bow contact and Classic Bind cuffs.";
            timer.Start();
        };
        Closing+=(_,e)=>{if(busy)e.Cancel=true;};
        Closed+=(_,_)=>{closed=true;timer.Stop();releaseId();var old=session;session=null;old?.Dispose();};
    }
    void refresh(){
        try{
            if(!File.Exists(log))return;
            var line=File.ReadLines(log).LastOrDefault()??"";
            if(line==last)return;last=line;
            if(!line.StartsWith("tick=")){
                state.Text=line.Contains("unavailable")?line:line.Contains("callbacks installed")?"ASJM loaded · waiting for an outfit":line;
                return;
            }
            var f=line.Split(' ').Select(x=>x.Split('=')).Where(x=>x.Length==2).ToDictionary(x=>x[0],x=>x[1]);
            int upper=int.Parse(f["state"]),lower=int.Parse(f["lower"]);
            string row(string name,int rc,int bit,string on,string count,string peak){
                string phase=rc==-10?"waiting":rc<0?"pose check "+rc:f[on]=="0"?"native":(rc&bit)!=0?"ASJM":"warming up";
                return name+"    "+phase+"    ·    "+f[count]+" updates    ·    "+f[peak]+" mm peak";
            }
            state.Text=f.TryGetValue("outfit",out var outfit)&&outfit!="0"?(upper>0&&lower>0?"ASJM · ":"Heelz · ")+(outfit switch {"321713"=>"Adventurer","321831"=>"Adventurer · cut","321772"=>"Adventurer · bandage","322203"=>"Blue Heron Tunic","321421"=>"Serpent Guard","324262"=>"Leather Jacket",_=>"alternate outfit"}):upper==-10&&lower==-10?"Waiting for a supported outfit":
                upper==-10?"Lower body only • chest rig missing":
                lower==-10?"Chest only • lower rig missing":
                upper<0||lower<0?"Check the affected region below":
                upper>0&&lower==3?"ASJM active on all three regions":
                "ASJM outfit detected";
            info.Text=row("Chest",upper,1,"enabled","writes","peak_mm")+"\n"+
                row("Glutes",lower,1,"glute_on","glutes","glute_mm")+"\n"+
                row("Thighs",lower,2,"thigh_on","thighs","thigh_mm");
            string signal=f["contact"]=="0"?"off":upper<=0?"waiting for chest":f["grid"]=="0"?"HD mesh required":
                f["phase"] switch {"0"=>"no recent bow pose","1"=>"pose out of range","2"=>"away from back","4"=>"checking stow","5"=>"gun held","6"=>"no recent bow draw","7"=>"waiting for bow to return","3"=>f["depth"]=="0.00"?"stowed / clear":"stowed / contact",_=>"waiting"};
            info.Text+="\nBow    "+signal+"    ·    "+f["bow"]+"    ·    "+f["depth"]+" mm    ·    "+f["touches"]+" updates"; if(f["baked"]=="1")info.Text+="\nBaked tension    "+f["tension"]+" N    ·    string adjustment    "+f["shift"]+" mm";
            if(f.TryGetValue("lighting",out var lit))
                info.Text+="\nGroove lighting    "+(lit=="0"?"off":f["shading"]=="1"?"active":"waiting for contact");
            if(f.TryGetValue("ao",out var cavity))
                info.Text+="    ·    AO signal    "+(cavity=="0"?"off":f["cavity"]);
            if(f.TryGetValue("paint",out var brush))
                info.Text+="    ·    Paint    "+(brush=="0"?"off":f["fade"]);
            if(f.TryGetValue("h2",out var mode)){
                string label=mode switch{
                    "0"=>"unavailable", "1"=>"waiting for both outfit pieces", "2"=>"off",
                    "3"=>"scripted camera · shoes only", "4"=>"transition · shoes only",
                    "5"=>"pose limit · shoes only","7"=>"shoes only", "6"=>f["hmm"]+" mm lift   ·   clip "+f["hclip"],
                    _=>"waiting"};
                if((mode=="6"||mode=="7")&&f.TryGetValue("route",out var route)){
                    string motion=route switch{
                        "1"=>"transition","2"=>"frozen pose","3"=>"stairs","4"=>"dodge","5"=>"balance",
                        "6"=>"climb · hands fixed","7"=>"pickup","8"=>"interaction","9"=>"weapon stance",
                        "10"=>"swimming","11"=>"airborne","12"=>"live stance",_=>""};
                    if(motion.Length>0)label+="    ·    "+motion;
                }
                info.Text+="\nFootwear    "+(f.GetValueOrDefault("shoes","")=="barefoot"?"Barefoot":label);
                if(f.TryGetValue("harness",out var mounted))info.Text+="\nHarness    "+(mounted=="0"?"overlay absent":f["kit"]=="1"?"hidden":"shown");
                if(f.TryGetValue("slots",out var slotReady))info.Text+=slotReady=="1"?"    ·    Cuffs available":"    ·    Slots unavailable";
                if(f.TryGetValue("upper_mm",out var mm)&&upper>0&&f.GetValueOrDefault("outfit","0")!="0")info.Text+="\nCurrent motion    "+mm+" mm chest    ·    "+f["lower_mm"]+" mm lower body";
                if(f.TryGetValue("hair_sent",out var countHair)){
                    var hairLabel=f["hair_on"]=="0"?"off":countHair=="0"?"waiting for head":countHair+" updates";
                    info.Text+="\nHair anchors    "+hairLabel+"    ·    "+f["shoe_draws"]+" shoe poses";
                }
            }
        }catch(IOException){}catch(KeyNotFoundException){}catch(FormatException){}


    }
    async Task finish(GameProcess ended){
        if(closed||session!=ended)return;
        session=null;cleaning=true;releaseId();canStart();
        state.Text="Game session ended";
        info.Text="Preparing the launcher for another session…";
        try{await Task.Run(()=>ended.Dispose());}
        catch(Exception e){state.Text="Session cleanup failed";info.Text=e.Message;return;}
        finally{cleaning=false;canStart();}
        if(closed)return;
        state.Text=gameOpen()?"SOTTR already running":idleState();
        info.Text=File.Exists(pending)?"Queued mods will apply when you press Apply settings or Launch SOTTR.":"Adjust settings or launch again from this window.";
        showMods?.Invoke();
    }
    void begin(){
        try{
            if(Process.GetProcessesByName("SOTTR").Length>0)throw new Exception("Exit SOTTR before launching ASJM.");
            if(!File.Exists(game)||digest(game)!=build)throw new Exception("This build requires the verified SOTTR 492 Steam game files.");
            int selected=footwear();
            if(selected<0)throw new Exception(shoeLabel(selected));
            if(selected!=installedOutfit)throw new Exception("Footwear changed. Refresh mods and try again.");
            if(File.Exists(Path.Combine(modDir,"bigfile._mod.asjm_native_physics.000.000.nfo")))throw new Exception("Disable the H2.8 development overlays before starting this release.");
            HookName=chosenPlugin(selected);
            if(!GameProcess.SupportsHooking(game,CdcGame.Shadow,out var reason))throw new Exception(reason);
            if(!IsVisible||session!=null||managerOpen())throw new Exception("Close Mod Manager and wait for the previous session to end.");
            last="";
            if(File.Exists(log))File.Move(log,log+".previous",true);
            state.Text="Starting SOTTR";info.Text="Leave this panel open while you play.";
            prepareSteam();
            var active=new GameProcess(game,CdcGame.Shadow);
            session=active;
            active.Exited+=()=>Dispatcher.UIThread.Post(async ()=>await finish(active));
            const string key="ASJM_OUTFIT_111";
            string? previous=Environment.GetEnvironmentVariable(key);
            const string bankKey="ASJM_BANK_112";
            string? previousBank=Environment.GetEnvironmentVariable(bankKey);
            try{
                Environment.SetEnvironmentVariable(key,outfitToken(selected));
                Environment.SetEnvironmentVariable(bankKey,selected>0?bankToken:null);
                active.Start();
            }finally{Environment.SetEnvironmentVariable(bankKey,previousBank);Environment.SetEnvironmentVariable(key,previous);}
        }catch(Exception e){
            releaseId();var failed=session;session=null;failed?.Dispose();
            state.Text="Launch stopped";info.Text=e.Message;
            File.WriteAllText(Path.Combine(root,"Launch-error.txt"),e.Message);
        }
    }
}
