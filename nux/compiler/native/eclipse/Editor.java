package nux;

import org.eclipse.ui.editors.text.TextEditor;
import org.eclipse.jface.text.*;
import org.eclipse.jface.text.rules.*;
import org.eclipse.jface.text.source.*;
import org.eclipse.jface.text.presentation.*;
import org.eclipse.swt.SWT;
import org.eclipse.swt.widgets.Display;

public final class Editor extends TextEditor {
    public Editor() {
        setSourceViewerConfiguration(new SourceViewerConfiguration() {
            public String[] getDefaultPrefixes(ISourceViewer viewer, String contentType) {
                return new String[]{"#",""};
            }
            public IPresentationReconciler getPresentationReconciler(ISourceViewer viewer) {
                Display d = viewer.getTextWidget().getDisplay();
                boolean dark = viewer.getTextWidget().getBackground().getRed()<128;
                var keyword = new Token(new TextAttribute(null,null,SWT.BOLD));
                var comment = new Token(new TextAttribute(d.getSystemColor(dark?SWT.COLOR_GREEN:SWT.COLOR_DARK_GREEN)));
                var literal = new Token(new TextAttribute(d.getSystemColor(dark?SWT.COLOR_CYAN:SWT.COLOR_DARK_BLUE)));
                var words = new WordRule(new IWordDetector(){
                    public boolean isWordStart(char c){return Character.isJavaIdentifierStart(c);}
                    public boolean isWordPart(char c){return Character.isJavaIdentifierPart(c);}
                },new Token(new TextAttribute(null)));
                for(String word:("use as func export struct type var let const mut if else while for in " +
                    "return break continue true false bool char string int usize i8 i16 i32 i64 u8 u16 u32 u64 f32 f64 void").split(" "))
                    words.addWord(word,keyword);
                var scanner=new RuleBasedScanner();
                scanner.setRules(new IRule[]{new EndOfLineRule("#",comment),
                    new SingleLineRule("\"","\"",literal),new SingleLineRule("'","'",literal,'\\'),
                    new NumberRule(literal),words});
                var repair=new DefaultDamagerRepairer(scanner);
                var result=new PresentationReconciler();
                result.setDamager(repair,IDocument.DEFAULT_CONTENT_TYPE);
                result.setRepairer(repair,IDocument.DEFAULT_CONTENT_TYPE);
                return result;
            }
        });
    }
}
