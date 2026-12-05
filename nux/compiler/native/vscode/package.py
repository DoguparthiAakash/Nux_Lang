from pathlib import Path
import json,zipfile
root=Path(__file__).resolve().parent
version=json.loads((root/'package.json').read_text())['version']
with zipfile.ZipFile(root.parent/'out'/('nux-lang-'+version+'.vsix'),'w',zipfile.ZIP_DEFLATED) as z:
    z.writestr('extension.vsixmanifest',f'''<PackageManifest Version="2.0.0" xmlns="http://schemas.microsoft.com/developer/vsx-schema/2011">
<Metadata><Identity Language="en-US" Id="nux-lang" Version="{version}" Publisher="NuxLanguage"/>
<DisplayName>Nux Language</DisplayName><Description>Nux compiler integration</Description>
<Properties><Property Id="Microsoft.VisualStudio.Code.Engine" Value="^1.74.0"/></Properties></Metadata>
<Installation><InstallationTarget Id="Microsoft.VisualStudio.Code"/></Installation><Dependencies/>
<Assets><Asset Type="Microsoft.VisualStudio.Code.Manifest" Path="extension/package.json" Addressable="true"/></Assets></PackageManifest>''')
    types=dict(json='application/json',js='application/javascript',png='image/png',vsixmanifest='text/xml',md='text/plain')
    z.writestr('[Content_Types].xml','<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'+''.join(f'<Default Extension="{ext}" ContentType="{mime}"/>' for ext,mime in types.items())+'<Override PartName="/extension/LICENSE" ContentType="text/plain"/></Types>')
    for name in ['package.json','extension.js','grammar.json','snippets.json','language.json','LICENSE','icons/logo.png','icons/nux_file_icon.png']:
        z.write(root/name,'extension/'+name)
    z.write(root.parent/'EDITORS.md','extension/README.md')
