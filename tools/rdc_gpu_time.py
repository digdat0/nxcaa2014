# nxcaa2014: GPU time per draw and per render pass of a RenderDoc capture (run inside qrenderdoc, like rdc_passes.py):
#   RDC_IN = capture, RDC_OUT = folder for gpu_time.txt
# Uses RenderDoc's GPU Duration counter on the PC's GPU. Only the SHARES between passes and draws mean anything
# for the Switch (the A57/Maxwell console is the judge); never read these as milliseconds on the console.
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
log = open(os.path.join(OUT, "gpu_time.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def flatten(actions, out):
    for a in actions:
        out.append(a)
        flatten(a.children, out)
    return out


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    if status != rd.ResultCode.Succeeded:
        raise RuntimeError("open capture: %s" % status)
    textures = {t.resourceId: t for t in controller.GetTextures()}
    actions = flatten(controller.GetRootActions(), [])
    draws = [a for a in actions if a.flags & (rd.ActionFlags.Drawcall | rd.ActionFlags.Dispatch | rd.ActionFlags.Copy | rd.ActionFlags.Resolve | rd.ActionFlags.Clear)]
    counters = controller.EnumerateCounters()
    if rd.GPUCounter.EventGPUDuration not in counters:
        raise RuntimeError("no GPU duration counter on this GPU/API")
    results = controller.FetchCounters([rd.GPUCounter.EventGPUDuration])
    say("counters", len(counters), "results", len(results))
    for c in counters:
        say("  counter", str(c), controller.DescribeCounter(c).name)
    say("GPU", str(controller.GetAPIProperties().pipelineType), "events", len(draws))
    dur = {}
    for r in results:
        dur[r.eventId] = r.value.d
    total = sum(dur.values())
    say("events with a time", len(dur), "total GPU s", "%.6f" % total)
    # per pass (consecutive draws into one colour target, as rdc_passes.py)
    passes = []
    for a in actions:
        if a.eventId not in dur:
            continue
        is_draw = bool(a.flags & rd.ActionFlags.Drawcall)
        target = a.outputs[0] if is_draw and len(a.outputs) and a.outputs[0] != rd.ResourceId.Null() else None
        if is_draw and passes and passes[-1]["target"] == target and passes[-1]["kind"] == "draw":
            p = passes[-1]
        else:
            p = {"target": target, "kind": "draw" if is_draw else "other", "first": a.eventId, "last": a.eventId, "n": 0, "t": 0.0}
            passes.append(p)
        p["last"] = a.eventId
        p["n"] += 1
        p["t"] += dur[a.eventId]
    say("passes (share of the frame's GPU time)")
    for p in passes:
        t = textures.get(p["target"])
        desc = "%dx%d %s" % (t.width, t.height, t.format.Name()) if t else "-"
        if p["t"] / total >= 0.005:
            say("  events %d-%d %s n=%d %.3f ms %.1f%% %s" % (p["first"], p["last"], p["kind"], p["n"], p["t"] * 1000, 100 * p["t"] / total, desc))
    say("slowest 40 events")
    by = {a.eventId: a for a in actions}
    for eid, d in sorted(dur.items(), key=lambda kv: -kv[1])[:40]:
        a = by.get(eid)
        nm = a.GetName(controller.GetStructuredFile()) if a else "?"
        say("  event %d %.4f ms %.1f%% verts %d inst %d  %s" % (eid, d * 1000, 100 * d / total, a.numIndices if a else 0, a.numInstances if a else 0, nm[:60]))
    controller.Shutdown()
    cap.Shutdown()
except Exception:
    say("ERROR", traceback.format_exc())
say("done")
log.close()

