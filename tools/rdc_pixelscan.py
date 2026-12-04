# NCAA 2014-nx: which draws changed a pixel (RenderDoc's PixelHistory returns nothing on these D3D12 captures, so the
# pixel is picked after every draw into the target instead), run inside qrenderdoc.
#   RDC_IN = capture, RDC_OUT = folder for pixelscan.txt, RDC_TARGET = resource id, RDC_RANGE = "first,last" events,
#   RDC_PICKS = "x:y;x:y;..."
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
TARGET = int(os.environ.get("RDC_TARGET", "0"))
FIRST, LAST = [int(v) for v in os.environ.get("RDC_RANGE", "0,0").split(",")]
PICKS = [tuple(int(v) for v in p.split(":")) for p in os.environ.get("RDC_PICKS", "").split(";") if p]
log = open(os.path.join(OUT, "pixelscan.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def draws(actions):
    for a in actions:
        if a.flags & rd.ActionFlags.Drawcall or a.flags & rd.ActionFlags.Clear:
            yield a
        for child in draws(a.children):
            yield child


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    textures = {int(t.resourceId): t for t in controller.GetTextures()}
    target = textures[TARGET]
    last = [None] * len(PICKS)
    for a in draws(controller.GetRootActions()):
        if a.eventId < FIRST or a.eventId > LAST:
            continue
        controller.SetFrameEvent(a.eventId, False)
        for i, (x, y) in enumerate(PICKS):
            value = controller.PickPixel(target.resourceId, x, y, rd.Subresource(0, 0, 0), rd.CompType.Typeless)
            text = ", ".join("%.4f" % v for v in value.floatValue)
            if text != last[i]:
                say("event", a.eventId, "indices", a.numIndices, "pixel", x, y, "->", text)
                last[i] = text
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
