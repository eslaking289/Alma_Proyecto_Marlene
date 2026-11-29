import {useEffect, useRef, useState} from 'react';
import {WifiOff} from 'lucide-react';
import {useOnlineStatus} from './hooks/usePWAInstall';

type SimulatorTab = 'par' | 'calc' | 'sens' | 'ver';

const NAV_ITEMS: Array<{id: SimulatorTab; label: string}> = [
  {id: 'par', label: 'Parámetros'},
  {id: 'calc', label: 'Cálculos'},
  {id: 'sens', label: 'Sensibilidad'},
  {id: 'ver', label: 'Verificación'},
];

export default function App() {
  const iframeRef = useRef<HTMLIFrameElement>(null);
  const [activeTab, setActiveTab] = useState<SimulatorTab>('par');
  const isOnline = useOnlineStatus();

  useEffect(() => {
    const handleMessage = (event: MessageEvent) => {
      if (event.origin !== window.location.origin) return;
      const data = event.data as {type?: string; tab?: string} | null;
      if (
        data?.type === 'biorreactor:tabChanged' &&
        (data.tab === 'par' ||
          data.tab === 'calc' ||
          data.tab === 'sens' ||
          data.tab === 'ver')
      ) {
        setActiveTab(data.tab);
      }
    };
    window.addEventListener('message', handleMessage);
    return () => window.removeEventListener('message', handleMessage);
  }, []);

  const syncIframeThemeAndTab = (tab: SimulatorTab) => {
    const win = iframeRef.current?.contentWindow;
    if (!win) return;
    win.postMessage({type: 'biorreactor:setTheme', theme: 'dark'}, window.location.origin);
    win.postMessage({type: 'biorreactor:setTab', tab}, window.location.origin);
  };

  const handleSelectTab = (tab: SimulatorTab) => {
    setActiveTab(tab);
    iframeRef.current?.contentWindow?.postMessage(
      {type: 'biorreactor:setTab', tab},
      window.location.origin,
    );
  };

  return (
    <div className="flex h-screen flex-col overflow-hidden bg-[#1d1c19] text-[#f4ead3]">
      <header className="flex shrink-0 items-center justify-between gap-8 border-b-2 border-[#4a463c] bg-[#2b2924] px-4 py-2.5 sm:px-6">
        <a
          href="/"
          className="whitespace-nowrap shrink-0 text-base font-bold tracking-tight text-[#f4ead3] focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#6ec0d0]"
        >
          Biorreactor
        </a>

        <nav
          aria-label="Secciones del simulador"
          className="hidden items-center gap-6 md:flex"
        >
          {NAV_ITEMS.map((item) => {
            const isActive = activeTab === item.id;
            return (
              <button
                key={item.id}
                type="button"
                aria-pressed={isActive}
                onClick={() => handleSelectTab(item.id)}
                className={`whitespace-nowrap shrink-0 border-b-2 py-1 text-xs font-bold transition-colors focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#6ec0d0] ${
                  isActive
                    ? 'border-[#6ec0d0] text-[#6ec0d0]'
                    : 'border-transparent text-[#d8cfbb] hover:text-[#f4ead3]'
                }`}
              >
                {item.label}
              </button>
            );
          })}
        </nav>
      </header>

      <main className="relative min-h-0 flex-1 bg-[#1d1c19]">
        <iframe
          ref={iframeRef}
          src="/Biorreactor.html"
          onLoad={() => syncIframeThemeAndTab(activeTab)}
          title="Simulador de biorreactor con serpentín helicoidal"
          className="h-full w-full border-0 bg-[#1d1c19]"
        />

        {!isOnline && (
          <div
            role="status"
            className="fixed bottom-4 left-4 z-40 flex items-center gap-2 rounded-lg border-2 border-[#f4ead3] bg-[#2b2924] px-3 py-1.5 text-xs font-bold text-[#f5a524] shadow-[4px_4px_0_#0b0b0b]"
          >
            <WifiOff className="h-3.5 w-3.5 shrink-0" aria-hidden="true" />
            <span>Modo sin conexión</span>
          </div>
        )}
      </main>
    </div>
  );
}
