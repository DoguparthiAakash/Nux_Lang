const v = require('vscode');
const fs = require('fs'), path = require('path'), os = require('os');
const {execFile} = require('child_process');

function compiler() {
    const local = path.join(os.homedir(),'AppData','Local');
    const configured = v.workspace.getConfiguration('nux').get('compilerPath');
    const exe = configured || [path.join(local,'Nux/current/nux.exe'),
        path.join(local,'Programs/Nux/preview-18/nux.exe'),path.join(local,'Programs/Nux/preview-17/nux.exe'),path.join(local,'Programs/Nux/preview-16/nux.exe')].find(fs.existsSync);
    if (!exe || !path.isAbsolute(exe) || !fs.existsSync(exe))
        throw Error('Set Nux: Compiler Path to your trusted SDK nux.exe in User Settings.');
    return exe;
}
function project(dir) {
    while (true) {
        if (fs.existsSync(path.join(dir,'Bonfort.toml'))) return dir;
        const parent=path.dirname(dir);
        if(parent===dir)return;
        dir=parent;
    }
}
function activate(ctx) {
    const diagnostics=v.languages.createDiagnosticCollection('nux');
    const log=v.window.createOutputChannel('Nux');
    ctx.subscriptions.push(diagnostics,log);
    const pending=new Map();
    async function execute(command,doc,auto=false) {
        if(!v.workspace.isTrusted)throw Error('Nux commands require a trusted workspace.');
        const exe=compiler();
        const standalone=['play','doctor'].includes(command);
        if(!standalone){
            if(!doc||doc.languageId!=='nux')throw Error('Open a .nux file first.');
            if((doc.isDirty||doc.isUntitled)&&!(await doc.save()))return;
            if(doc.uri.scheme!=='file')throw Error('Save to a local .nux file first.');
        }
        const dir=doc?.uri.scheme==='file'?path.dirname(doc.fileName):
            v.workspace.workspaceFolders?.[0]?.uri.fsPath||os.homedir();
        const root=project(dir);
        if(command==='test'&&!root)throw Error('Test requires a Bonfort project.');
        const cwd=root||dir;
        const args=standalone||root?[command]:[command,doc.fileName];
        if(command!=='check'){
            const task=new v.Task({type:'process'},v.TaskScope.Workspace,
                command,'Nux',new v.ProcessExecution(exe,args,{cwd}));
            task.presentationOptions={reveal:v.TaskRevealKind.Always,focus:command==='play'};
            return v.tasks.executeTask(task);
        }
        const entry=root?['main','lib'].map(n=>path.join(root,'src',n+'.nux')).find(fs.existsSync):null;
        const uri=entry?v.Uri.file(entry):doc.uri;
        const key=uri.toString(), ticket={}, version=doc.version;
        pending.set(key,ticket);
        await new Promise(resolve=>execFile(exe,args,{cwd,windowsHide:true,timeout:30000},(err,out,stderr)=>{
            resolve();
            if(pending.get(key)!==ticket)return;
            pending.delete(key);
            if(doc.version!==version)return;
            const text=(out+stderr).trim()||err?.message||'Check passed';
            log.appendLine(text);
            diagnostics.delete(uri);
            if(err){
                const m=/^nux: line (\d+): (.*)$/m.exec(text);
                const line=m?Math.max(0,+m[1]-1):0;
                diagnostics.set(uri,[new v.Diagnostic(new v.Range(line,0,line,1),m?m[2]:text)]);
            }
            if(!auto)log.show(true);
        }));
    }
    function invoke(command,doc,auto){
        return execute(command,doc,auto).catch(e=>{
            log.appendLine(String(e));
            if(!auto)v.window.showErrorMessage(e.message);
        });
    }
    for(const id of ['check','build','run','inspect','test','play','doctor'])
        ctx.subscriptions.push(v.commands.registerCommand('nux.'+id,()=>invoke(id,v.window.activeTextEditor?.document,false)));
    ctx.subscriptions.push(v.workspace.onDidSaveTextDocument(doc=>{
        if(doc.languageId==='nux'&&v.workspace.getConfiguration('nux').get('checkOnSave'))
            invoke('check',doc,true);
    }));
    ctx.subscriptions.push(v.languages.registerCompletionItemProvider('nux',{
        provideCompletionItems(doc,pos){
            const prefix=doc.lineAt(pos.line).text.slice(0,pos.character);
            let root;
            try{root=path.dirname(compiler());}catch{return [];}
            const libs=new Map();
            for(const folder of ['native/stdlib','bonfort/framework']){
                const dir=path.join(root,folder);
                if(fs.existsSync(dir))for(const file of fs.readdirSync(dir))
                    if(file.endsWith('.nux'))libs.set(file.slice(0,-4),path.join(dir,file));
            }
            if(/\buse(?:\s+|\s*<\s*)\w*$/.test(prefix))
                return [...libs.keys()].map(n=>new v.CompletionItem(n,v.CompletionItemKind.Module));
            const qualifier=/(\w+)::\w*$/.exec(prefix)?.[1];
            const code=doc.getText().replace(/"[^"\n]*"|'(?:\\.|[^'])'|#[^\n]*/g,' ');
            function normalizeImports(text){
                return text.replace(/\b(?:from\s*\.\s*std\s*:\s*:\s*)?use\s*<\s*(\w+)\s*>\s*(?:as\s*<\s*(\w+)\s*>\s*)?;/g,
                    (_,name,alias)=>'use '+name+(alias?' as '+alias:'')+';');
            }
            const sources=qualifier?[]:[code];
            const seen=new Set();
            function include(name){
                if(seen.has(name)||!libs.has(name))return;
                seen.add(name);
                const src=fs.readFileSync(libs.get(name),'utf8').replace(/"[^"\n]*"|'(?:\\.|[^'])'|#[^\n]*/g,' ');
                sources.push(src);
                for(const [,dep] of normalizeImports(src).matchAll(/\buse\s+(\w+)\s*;/g))include(dep);
            }
            for(const [,name,alias] of normalizeImports(code).matchAll(/\buse\s+(\w+)(?:\s+as\s+(\w+))?\s*;/g)){
                if(libs.has(name)&&(qualifier?qualifier===(alias||name):!alias))
                    include(name);
            }
            return sources.flatMap(src=>Array.from(src.matchAll(/\b(func|struct|type)\s+(\w+)[^{;\n]*/g),m=>{
                const item=new v.CompletionItem(m[2],m[1]==='func'?v.CompletionItemKind.Function:v.CompletionItemKind.Struct);
                item.detail=m[0].trim();
                return item;
            }));
        }
    },':','<'));
}
module.exports={activate};
