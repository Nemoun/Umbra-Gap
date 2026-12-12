// Windows-only authoring step. Decode and filter PNG with the system image codec.
// Each 512^2 RGBA layer contains linear relative luminance, roughness and GL normal XY.
const fs = require('node:fs');
const path = require('node:path');
const {spawnSync} = require('node:child_process');
const root = path.resolve(__dirname,'../assets');
const out = path.join(root,'textures/pbr');
const check = process.argv.includes('--check');
const names = ['Marble012','Plaster002','Wood067','WoodFloor043','Concrete031','Concrete044D',
    'Concrete046','Metal010','PavingStones111','Grass007','Ground103','Gravel043','sandy_gravel_02','sandstone_cracks'];
const edge = 512, count = edge*edge;
const codec = [
    'Add-Type -AssemblyName System.Drawing',
    "$ErrorActionPreference='Stop'",
    '$stream=[Console]::OpenStandardOutput()',
    'foreach($file in ($env:PBR_FILES | ConvertFrom-Json)){',
    '    $source=[Drawing.Image]::FromFile($file)',
    '    $h=512*$source.Height/$source.Width',
    '    if($h -notin 256,512){throw "Unexpected aspect ratio $file"}',
    '    $map=New-Object Drawing.Bitmap(512,512)',
    '    $g=[Drawing.Graphics]::FromImage($map)',
    '    $g.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic',
    '    $attr=New-Object Drawing.Imaging.ImageAttributes',
    '    $attr.SetWrapMode([Drawing.Drawing2D.WrapMode]::Tile)',
    '    for($y=0;$y -lt 512;$y+=$h){',
    '        $r=New-Object Drawing.Rectangle(0,$y,512,$h)',
    '        $g.DrawImage($source,$r,0,0,$source.Width,$source.Height,[Drawing.GraphicsUnit]::Pixel,$attr)',
    '    }',
    '    $g.Dispose();$source.Dispose();$attr.Dispose()',
    '    $bits=$map.LockBits([Drawing.Rectangle]::new(0,0,512,512),"ReadOnly","Format32bppArgb")',
    '    $data=New-Object byte[] (512*512*4)',
    '    [Runtime.InteropServices.Marshal]::Copy($bits.Scan0,$data,0,$data.Length)',
    '    $stream.Write($data,0,$data.Length)',
    '    $map.UnlockBits($bits);$map.Dispose()',
    '}'
].join('\n');
// Published textures must remain testable without the ignored source packs.
if (process.argv.includes('--verify')) {
    for (const name of names) {
        const file = fs.readFileSync(path.join(out,name+'.tga'));
        if (file.length!==18+count*4 || file[2]!==2 || file.readUInt16LE(12)!==edge ||
            file.readUInt16LE(14)!==edge || file[16]!==32 || file[17]!==8)
            throw Error('Malformed PBR texture '+name);
        for(const channel of [0,1,2,3]) {
            let min=255, max=0;
            for(let i=18+channel;i<file.length;i+=4) {
                min=Math.min(min,file[i]); max=Math.max(max,file[i]);
            }
            if (min===max) throw Error(name+' constant channel '+channel);
        }
    }
    process.exit(0);
}
if (!check) fs.mkdirSync(out,{recursive:true});
for (const name of names) {
    const haven = name.startsWith('sand');
    const folder = haven ? name+'_2k/textures' : (name==='Wood067'?'DarkWood':name)+'_2K-PNG';
    const files = (haven?['diff','nor_gl','arm']:['Color','NormalGL','Roughness']).map(s=>
        path.join(root,'incoming/PBR',folder,name+(haven?'_'+s+'_2k':'_2K-PNG_'+s)+'.png'));
    const {stdout,stderr,status} = spawnSync('powershell.exe',['-NoProfile','-NonInteractive','-Command',codec],
        {maxBuffer:4*count*4,env:{...process.env,PBR_FILES:JSON.stringify(files)}});
    if(status!==0 || stdout.length!==12*count) throw Error(name+' '+stderr);
    const pixels=Buffer.alloc(18+4*count);
    pixels[2]=2; pixels[13]=pixels[15]=2; pixels[16]=32; pixels[17]=8;
    const luma=i=>(stdout[i]*.0722+stdout[i+1]*.7152+stdout[i+2]*.2126)/255;
    let sum=0, squares=0;
    for(let i=0;i<4*count;i+=4) {
        const v=luma(i);
        sum+=v; squares+=v*v;
    }
    const mean=sum/count, deviation=Math.sqrt(squares/count-mean*mean);
    const clamp=v=>Math.round(Math.min(255,Math.max(0,v)));
    for(let i=0;i<4*count;i+=4) {
        const x=i/4%edge, y=Math.floor(i/(4*edge));
        const dest=18+4*((edge-1-y)*edge+x);
        pixels[dest]=stdout[i+4*count+2];
        pixels[dest+1]=stdout[i+8*count+1]; // green is roughness in ARM
        pixels[dest+2]=clamp(128+36*(luma(i)-mean)/Math.max(.045,deviation));
        pixels[dest+3]=stdout[i+4*count+1];
    }
    const target=path.join(out,name+'.tga');
    if(check) {
        if(!fs.readFileSync(target).equals(pixels)) throw Error('Regenerate '+target);
    } else fs.writeFileSync(target,pixels);
    console.log(name, 'mean', mean.toFixed(3), 'deviation', deviation.toFixed(3));
}
