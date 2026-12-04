# NCAA 2014-nx: the arguments of chosen API calls of a RenderDoc capture (copies, resolves), run inside qrenderdoc.
#   RDC_IN = capture, RDC_OUT = folder for copyargs.txt, RDC_EVENTS = "e1,e2,..."
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
EVENTS = {int(e) for e in os.environ.get("RDC_EVENTS", "").split(",") if e.strip()}
log = open(os.path.join(OUT, "copyargs.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def walk(actions):
    for a in actions:
        yield a
        for c in walk(a.children):
            yield c


def dump(obj, depth):
    for i in range(obj.NumChildren()):
        c = obj.GetChild(i)
        if c.NumChildren():
            say("  " * depth + c.name)
            if depth < 4:
                dump(c, depth + 1)
        else:
            kind = str(c.type.basetype)
            if "Resource" in kind:
                value = int(c.AsResourceId())
            elif "String" in kind or "Enum" in kind:
                value = c.AsString()
            elif "Float" in kind:
                value = c.AsFloat()
            else:
                value = c.AsInt()
            say("  " * depth + c.name, value)


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    sfile = controller.GetStructuredFile()
    for a in walk(controller.GetRootActions()):
        for ev in a.events:
            if ev.eventId in EVENTS:
                chunk = sfile.chunks[ev.chunkIndex]
                say("== event", ev.eventId, chunk.name)
                dump(chunk, 1)
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
