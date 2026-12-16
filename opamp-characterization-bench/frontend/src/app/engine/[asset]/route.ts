import { readFile } from "node:fs/promises";
import path from "node:path";

const files = ["ngspice.js", "COPYING", "LICENSE"];
export const dynamic = "force-static";
export function generateStaticParams() {
  return files.map((asset) => ({ asset }));
}
export async function GET(
  _: Request,
  { params }: { params: Promise<{ asset: string }> },
) {
  const { asset } = await params;
  if (!files.includes(asset)) return new Response(null, { status: 404 });
  const bytes = await readFile(
    path.join(process.cwd(), "node_modules/@o.z/ngspice-wasm", asset),
  );
  return new Response(new Uint8Array(bytes), {
    headers: {
      "Content-Type": asset.endsWith(".js") ? "text/javascript" : "text/plain",
      "Cache-Control": "public, max-age=86400",
    },
  });
}
