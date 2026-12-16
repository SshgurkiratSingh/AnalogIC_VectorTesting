import type { Metadata, Viewport } from "next";
import "@fontsource-variable/inter";
import "@fontsource-variable/jetbrains-mono";
import "./globals.css";

export const metadata: Metadata = {
  title: "AnalogIC · LM741 Bench",
  description:
    "Automated Op-Amp Characterization Bench – CD74HC4067 MUX matrix + ADS1115 16-bit ADC + Web Serial JSON-RPC dashboard",
};

export const viewport: Viewport = {
  themeColor: "#0c1016",
};

export default function RootLayout({
  children,
}: {
  children: React.ReactNode;
}) {
  return (
    <html lang="en" className="h-full bg-slate-950">
      <body className="min-h-full flex flex-col bg-slate-950 text-slate-100 antialiased">
        {children}
      </body>
    </html>
  );
}
