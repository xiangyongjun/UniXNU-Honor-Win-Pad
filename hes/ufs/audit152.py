"""HES static SID collision check, including disabled consumers. No CB grant."""
import subprocess
import sys


def audit(dts, usb):
    nodes = {}
    stack = []
    for line in dts.splitlines():
        line = line.strip()
        if line.endswith(" {"):
            stack.append(line[:-2].split()[-1].strip("/"))
            node = nodes.setdefault("/".join(stack) or "/", {})
        elif line == "};":
            stack.pop()
        elif " = " in line:
            key, val = line.split(" = ", 1)
            if key in ("phandle", "#iommu-cells", "iommus", "iommu-map"):
                if not val.startswith("<") or not val.endswith(">;"):
                    raise ValueError(line)
                node[key] = tuple(int(x, 0) for x in val[1:-2].split())
    apps, = nodes["/soc/apps-smmu@15000000"]["phandle"]
    providers = {n["phandle"][0]: n["#iommu-cells"] for n in nodes.values()
                 if "#iommu-cells" in n and "phandle" in n}
    targets = {64: usb, 96: "/soc/ufshc@1d84000"}
    for sid, path in targets.items():
        if nodes[path]["iommus"] != (apps, sid, 0):
            raise ValueError(path)
    count = ranges = 0
    for path, node in nodes.items():
        cells = node.get("iommus", ())
        for i in range(0, len(cells), 3):
            provider, stream, mask = cells[i:i+3]
            if providers[provider] != (2,):
                raise ValueError(path)
            if provider != apps:
                continue
            if (stream | mask) >= 0x8000:
                raise ValueError(path)
            count += 1
            for sid, owner in targets.items():
                if path != owner and ((stream ^ sid) & ~mask) == 0:
                    raise ValueError(f"{path} aliases {sid:#x}")
        cells = node.get("iommu-map", ())
        for i in range(0, len(cells), 4):
            _, provider, start, size = cells[i:i+4]
            if provider == apps:
                ranges += 1
                if not size or start + size > 0x8000 or any(start <= s < start+size for s in targets):
                    raise ValueError(f"{path} conflicting iommu-map")
    return count, ranges


if __name__ == "__main__":
    dtb = sys.argv[1]
    dts = subprocess.check_output(["dtc", "-q", "-I", "dtb", "-O", "dts", dtb], text=True)
    usb = subprocess.check_output(["fdtget", "-ts", dtb, "/__symbols__", "dwc3_0"], text=True).strip()
    print("D152 apps SMMU direct entries and ranges checked", audit(dts, usb))
