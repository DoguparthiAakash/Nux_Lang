package nux;

import java.io.*;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Map;
import java.util.concurrent.TimeUnit;
import org.eclipse.core.resources.*;
import org.eclipse.core.runtime.*;
import org.eclipse.equinox.app.*;

public final class Builder extends IncrementalProjectBuilder {
    static final String ID = "org.nux.compiler.builder";

    private boolean changed(IResourceDelta delta) {
        if (delta == null) return true;
        String folder = delta.getProjectRelativePath().segmentCount()==0 ? "" :
                        delta.getProjectRelativePath().segment(0);
        if (folder.equals("target") || folder.equals(".bonfort")) return false;
        if (delta.getResource() instanceof IFile)
            return delta.getKind()!=IResourceDelta.CHANGED ||
                (delta.getFlags() & IResourceDelta.CONTENT)!=0;
        for (var child : delta.getAffectedChildren()) if (changed(child)) return true;
        return false;
    }

    protected void clean(IProgressMonitor monitor) throws CoreException {
        for (var m : getProject().findMarkers(IMarker.PROBLEM,false,IResource.DEPTH_INFINITE))
            if (ID.equals(m.getAttribute(IMarker.SOURCE_ID,""))) m.delete();
    }

    protected IProject[] build(int kind, Map<String,String> args, IProgressMonitor monitor)
            throws CoreException {
        IProject p = getProject();
        if (kind != FULL_BUILD && !changed(getDelta(p))) return null;
        clean(monitor);
        try {
            Path home=Path.of(System.getProperty("user.home"),"AppData","Local");
            Path installed=home.resolve("Nux/current/nux.exe");
            if(!Files.isRegularFile(installed)) installed=home.resolve("Programs/Nux/preview-16/nux.exe");
            Path exe = Path.of(System.getenv().getOrDefault("NUX_ECLIPSE_COMPILER",installed.toString()));
            if (!exe.isAbsolute() || !Files.isRegularFile(exe))
                throw new IOException("Set NUX_ECLIPSE_COMPILER to the absolute SDK nux.exe path");
            if (!p.getFile("Bonfort.toml").exists()) throw new IOException("Missing Bonfort.toml");
            Path log = Files.createTempFile("nux-", ".log");
            try {
                Process proc = new ProcessBuilder(exe.toString(),"build")
                    .directory(p.getLocation().toFile()).redirectErrorStream(true)
                    .redirectOutput(log.toFile()).start();
                try {
                    while (!proc.waitFor(100,TimeUnit.MILLISECONDS))
                        if (monitor.isCanceled()) throw new OperationCanceledException();
                    if (proc.exitValue()!=0) {
                        try (var in = Files.newInputStream(log)) {
                            in.skipNBytes(Math.max(0,Files.size(log)-4096));
                            throw new IOException("Nux build failed\n"+new String(in.readNBytes(4096)));
                        }
                    }
                } finally {
                    if (proc.isAlive()) {
                        proc.descendants().forEach(ProcessHandle::destroyForcibly);
                        proc.destroyForcibly();
                    }
                }
            } finally { Files.deleteIfExists(log); }
            p.refreshLocal(IResource.DEPTH_INFINITE,monitor);
        } catch (IOException | InterruptedException e) {
            IResource target=p;
            int line=0;
            var match=java.util.regex.Pattern.compile("(?m)^nux: line ([1-9][0-9]{0,7}):").matcher(e.toString());
            var entry=p.getFile("src/main.nux");
            if (!entry.exists()) entry=p.getFile("src/lib.nux");
            if(match.find() && entry.exists()){
                target=entry;
                line=Integer.parseInt(match.group(1));
            }
            var m=target.createMarker(IMarker.PROBLEM);
            
            m.setAttributes(Map.of(IMarker.SOURCE_ID,ID,IMarker.SEVERITY,IMarker.SEVERITY_ERROR,
                                   IMarker.MESSAGE,e.toString()));
            if(line>0)m.setAttribute(IMarker.LINE_NUMBER,line);
        }
        return null;
    }

    public static final class Headless implements IApplication {
        public Object start(IApplicationContext context) throws Exception {
            String[] args=(String[])context.getArguments().get(IApplicationContext.APPLICATION_ARGS);
            if (args.length!=1) throw new IllegalArgumentException("Expected Bonfort project directory");
            var ws=ResourcesPlugin.getWorkspace();
            var config=ws.getDescription();
            config.setAutoBuilding(false);
            ws.setDescription(config);
            var dir=Path.of(args[0]).toRealPath();
            var desc=ws.loadProjectDescription(org.eclipse.core.runtime.Path.fromOSString(
                dir.resolve(".project").toString()));
            var p=ws.getRoot().getProject(desc.getName());
            if (!p.exists()) {
                desc.setLocationURI(dir.toUri());
                p.create(desc,null);
            }
            p.open(null);
            if (!Files.isSameFile(p.getLocation().toFile().toPath(),dir))
                throw new IOException("Workspace project name collision");
            p.refreshLocal(IResource.DEPTH_INFINITE,null);
            p.build(FULL_BUILD,ID,Map.of(),null);
            ws.save(true,null);
            for (var m:p.findMarkers(IMarker.PROBLEM,false,IResource.DEPTH_INFINITE))
                if (ID.equals(m.getAttribute(IMarker.SOURCE_ID,""))) {
                    System.err.println(m.getResource().getProjectRelativePath()+":"+m.getAttribute(IMarker.LINE_NUMBER,0)+" "+m.getAttribute(IMarker.MESSAGE,"Build failed"));
                    return 1;
                }
            return EXIT_OK;
        }
        public void stop() {}
    }
}

