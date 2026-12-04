# NCAA 2014-nx: steps the pixel shader of one draw at one pixel with RenderDoc's debugger and prints every value it
# computes (run inside qrenderdoc; tools/rdc_run.ps1 sets the environment), to find the term that blacks a surface.
#   RDC_IN = capture, RDC_OUT = folder for debug.txt, RDC_PICKS = "event:x:y"
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
EVENT, X, Y = [int(v) for v in os.environ.get("RDC_PICKS", "0:0:0").split(":")]
log = open(os.path.join(OUT, "debug.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def values(v):
    n = max(v.rows * v.columns, 1)
    if v.type in (rd.VarType.Float, rd.VarType.Double, rd.VarType.Half):
        data = v.value.f64v if v.type == rd.VarType.Double else v.value.f32v
        return " ".join("%.6g" % data[i] for i in range(n))
    return " ".join("%d" % v.value.s32v[i] for i in range(n))


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    controller.SetFrameEvent(EVENT, True)
    trace = controller.DebugPixel(X, Y, rd.DebugPixelInputs())
    say("debugger", trace.debugger is not None)
    for v in trace.inputs:
        say("in", v.name, values(v))
        for m in v.members:
            say("in", m.name, values(m))
    steps = 0
    while trace.debugger is not None and steps < 20000:
        states = controller.ContinueDebug(trace.debugger)
        if not states:
            break
        for s in states:
            steps += 1
            for c in s.changes:
                v = c.after
                if not v.name:
                    continue
                if v.members:
                    say(v.name, "{", "; ".join("%s=%s" % (m.name, values(m)) for m in v.members), "}")
                else:
                    say(v.name, "=", values(v))
    say("steps", steps)
    controller.FreeTrace(trace)
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
