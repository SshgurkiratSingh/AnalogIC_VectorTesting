// LM741 PDIP, top view. Pin numbers follow TI SNOSC25D, section 5.
export default function Package() {
  const pins = ["NULL", "IN−", "IN+", "V−", "NULL", "OUT", "V+", "NC"];
  return (
    <svg
      className="package"
      viewBox="0 0 260 128"
      role="img"
      aria-label="LM741 DIP-8 top view"
    >
      <defs>
        <linearGradient id="mold" x2=".4" y2="1">
          <stop stopColor="#3f4957" />
          <stop offset="1" stopColor="#161b24" />
        </linearGradient>
        <linearGradient id="leg" x2="0" y2="1">
          <stop stopColor="#586477" />
          <stop offset=".32" stopColor="#dce6ee" />
          <stop offset=".7" stopColor="#8b9aa9" />
          <stop offset="1" stopColor="#556576" />
        </linearGradient>
      </defs>
      {pins.map((name, i) => {
        const left = i < 4,
          y = 25 + (left ? i : 7 - i) * 26;
        const color =
          i === 5
            ? "#5bd7ff"
            : i === 3 || i === 6
              ? "#52dbc0"
              : i === 1 || i === 2
                ? "#ffcf73"
                : "#9daabb";
        return (
          <g key={i} transform={`translate(0,${y})`}>
            <rect
              x={left ? 79 : 162}
              y="-5"
              width="19"
              height="10"
              rx="1.5"
              fill="url(#leg)"
            />
            <path
              d={left ? "M51 0H78" : "M182 0H209"}
              stroke={color}
              opacity=".48"
            />
            <text
              x={left ? 43 : 217}
              textAnchor={left ? "end" : "start"}
              y="4"
              fill={color}
            >
              {name}
            </text>
            <text
              x={left ? 64 : 196}
              y="-4"
              textAnchor="middle"
              fontSize="9"
              fill="#8796a8"
            >
              {i + 1}
            </text>
          </g>
        );
      })}
      <rect
        x="93"
        y="5"
        width="74"
        height="118"
        rx="6"
        fill="url(#mold)"
        stroke="#515e70"
      />
      <rect x="98" y="10" width="64" height="108" rx="3" fill="#202734" />
      <path d="M122 5a8 8 0 0 0 16 0" fill="#0b111a" stroke="#526073" />
      <circle cx="107" cy="21" r="3.3" fill="#0d121b" stroke="#45515e" />
      <g textAnchor="middle">
        <text x="130" y="65" fill="#e3eaf3" fontSize="15" letterSpacing="1">
          LM741
        </text>
        <text x="130" y="82" fontSize="10" fill="#9babbf">
          DIP–8
        </text>
      </g>
    </svg>
  );
}
