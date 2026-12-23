import json,sys
for n in sys.argv[1:]:
    g=json.load(open('C:/dev/skzg-pruebas/marea/fotos/%s.json'%n,encoding='utf-8'))['shape']['gestos']
    print(n,'total',g['total'],'mal',g['mal'])
    for p in g['pasos']:
        if not p['bien']: print('   ',p)
