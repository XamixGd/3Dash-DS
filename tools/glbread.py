import sys,json,struct,math
def load(p):
    d=open(p,'rb').read(); 
    jl,_=struct.unpack('<II',d[12:20]); j=json.loads(d[20:20+jl]); off=20+jl+8; b=d[off:]
    return j,b
def acc(j,b,i):
    a=j['accessors'][i]; bv=j['bufferViews'][a['bufferView']]
    n={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]; ct=a['componentType']
    fmt={5126:'f',5123:'H',5125:'I',5121:'B',5120:'b',5122:'h'}[ct]; sz=struct.calcsize(fmt)
    o=bv.get('byteOffset',0)+a.get('byteOffset',0); st=bv.get('byteStride') or n*sz
    return [struct.unpack_from('<'+fmt*n,b,o+k*st) for k in range(a['count'])]
def mat(t,r,s):
    x,y,z,w=r; R=[[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]]
    return [[R[i][k]*s[k] for k in range(3)]+[t[i]] for i in range(3)]
def mul(A,B):
    A=A+[[0,0,0,1]]; B=B+[[0,0,0,1]]
    return [[sum(A[i][k]*B[k][c] for k in range(4)) for c in range(4)] for i in range(3)]
def walk(j,b,ni,M,out,path):
    n=j['nodes'][ni]
    L=mat(n.get('translation',[0,0,0]),n.get('rotation',[0,0,0,1]),n.get('scale',[1,1,1])) if 'matrix' not in n else None
    W=mul(M,L)
    if 'mesh' in n:
        for pr in j['meshes'][n['mesh']]['primitives']:
            pos=acc(j,b,pr['attributes']['POSITION']); idx=[i[0] for i in acc(j,b,pr['indices'])] if 'indices' in pr else list(range(len(pos)))
            wp=[tuple(sum(W[i][k]*(p[k] if k<3 else 1) for k in range(4)) for i in range(3)) for p in pos]
            m=j['materials'][pr['material']] if 'material' in pr else {}
            out.append((path+'/'+n.get('name',''),m.get('name'),m.get('pbrMetallicRoughness',{}).get('baseColorFactor'),wp,idx))
    for c in n.get('children',[]): walk(j,b,c,W,out,path+'/'+n.get('name',''))
def tris(p):
    j,b=load(p); out=[]
    I=[[1,0,0,0],[0,1,0,0],[0,0,1,0]]
    for r in j['scenes'][j.get('scene',0)]['nodes']: walk(j,b,r,I,out,'')
    return j,out
if __name__=='__main__':
    j,out=tris(sys.argv[1])
    print([n.get('name') for n in j['nodes']][:20], 'anims',len(j.get('animations',[])))
    for path,mn,col,wp,idx in out:
        xs=[p[0] for p in wp];ys=[p[1] for p in wp];zs=[p[2] for p in wp]
        print(path[-40:],mn,col and [round(c,2) for c in col],'tris',len(idx)//3,'bbox x[%.2f,%.2f] y[%.2f,%.2f] z[%.2f,%.2f]'%(min(xs),max(xs),min(ys),max(ys),min(zs),max(zs)))
