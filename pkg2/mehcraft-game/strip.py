import zipfile,sys,re
# Makes a local, unsigned copy of the user's own client.jar. Every class and resource is copied as is.
a,b=sys.argv[1:3]
with zipfile.ZipFile(a) as i, zipfile.ZipFile(b,'w',zipfile.ZIP_DEFLATED) as o:
    for e in i.infolist():
        n=e.filename
        if re.match(r'META-INF/[^/]+\.(SF|RSA|DSA|EC)$',n): continue
        d=i.read(e)
        if n=='META-INF/MANIFEST.MF': d=re.split(rb'\r?\n\r?\n',d)[0]+b'\r\n\r\n'
        z=zipfile.ZipInfo(n,e.date_time); z.compress_type=e.compress_type; o.writestr(z,d)
