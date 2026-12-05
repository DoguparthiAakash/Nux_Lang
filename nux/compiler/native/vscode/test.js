const v=require('vscode'),assert=require('assert'),fs=require('fs'),path=require('path');
exports.run=async()=>{
    const root=v.workspace.workspaceFolders[0].uri.fsPath;
    const file=path.join(root,'hello world.nux');
    fs.writeFileSync(file,'from.std::use<util>as<d>;\nfunc main(){missing();}');
    const doc=await v.workspace.openTextDocument(file);
    await v.window.showTextDocument(doc);
    assert.equal(doc.languageId,'nux');
    await v.commands.executeCommand('nux.check');
    assert.equal(v.languages.getDiagnostics(doc.uri)[0].range.start.line,1);
    const edit=new v.WorkspaceEdit();
    edit.replace(doc.uri,doc.lineAt(1).range,'func main(){println(d::ordinal(1,1,1));}');
    await v.workspace.applyEdit(edit);
    await doc.save();
    await v.window.showTextDocument(doc);
    await v.commands.executeCommand('nux.check');
    assert.equal(v.languages.getDiagnostics(doc.uri).length,0);
    const items=await v.commands.executeCommand('vscode.executeCompletionItemProvider',doc.uri,new v.Position(1,doc.lineAt(1).text.indexOf('ordinal')));
    assert(items.items.some(i=>i.label==='ordinal'));
    await v.window.showTextDocument(doc);
    const done=new Promise((resolve,reject)=>{
        const timer=setTimeout(()=>reject(Error('task timeout')),20000);
        const sub=v.tasks.onDidEndTaskProcess(e=>{sub.dispose();clearTimeout(timer);resolve(e.exitCode)});
    });
    await v.commands.executeCommand('nux.run');
    assert.equal(await done,0);
    fs.writeFileSync(path.join(root,'passed.txt'),'VS Code diagnostics, completion and native run passed');
};
