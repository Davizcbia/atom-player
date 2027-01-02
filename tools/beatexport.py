# Turns "Beat This!" small0.ckpt into models/beat.onnx (needs PyTorch and the files of github.com/CPJKU/beat_this in ./src).
import sys,types,importlib.util,torch,time,numpy as np
torch.set_num_threads(1)
pk=types.ModuleType('beat_this'); pk.__path__=['src']; sys.modules['beat_this']=pk
pm=types.ModuleType('beat_this.model'); pm.__path__=['src/model']; sys.modules['beat_this.model']=pm
from beat_this.model.beat_tracker import BeatThis
ck=torch.load('small0.ckpt',map_location='cpu',weights_only=False) if '--full' in sys.argv else torch.load('small0.ckpt',map_location='cpu',weights_only=True)
hp={k:v for k,v in ck['hyper_parameters'].items()}; print(hp)
import inspect
keys=set(inspect.signature(BeatThis.__init__).parameters); m=BeatThis(**{k:v for k,v in hp.items() if k in keys}).eval()
sd={(k[6:] if k.startswith('model.') else k).replace('_orig_mod.',''):v for k,v in ck['state_dict'].items()}
print(m.load_state_dict(sd,strict=False)); print('weights',sum(p.numel() for p in m.parameters()))
class W(torch.nn.Module):
    def __init__(s): super().__init__(); s.m=m
    def forward(s,x): o=s.m(x); return torch.stack([o['beat'],o['downbeat']],-1)
w=W(); x=torch.randn(1,600,128)
with torch.no_grad():
    y=w(x); t=time.time(); w(x); print('torch',time.time()-t,y.shape)
    torch.onnx.export(w,(x,),'beat.onnx',input_names=['mel'],output_names=['beats'],opset_version=17,dynamo=False)
import onnxruntime as ort
so=ort.SessionOptions(); so.intra_op_num_threads=1; s=ort.InferenceSession('beat.onnx',so)
t=time.time(); z=s.run(None,{'mel':x.numpy()})[0]; z=s.run(None,{'mel':x.numpy()})[0]; print('ort 2 runs of 12 s of sound, one thread',round(time.time()-t,3),'differs at most',float(np.abs(z-y.numpy()).max()))
