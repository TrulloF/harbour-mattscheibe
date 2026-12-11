.pragma library

// Channel order, names, colours, logos and fallback stream URLs.
// Taken from Zapp (https://github.com/mediathekview/zapp: app/src/main/res/raw/channels.json and the
// channel_logo_* vector drawables, converted to SVG), Copyright (c) Christine Coenen and contributors,
// MIT License. The logos are trademarks of the respective broadcasters.
// Current stream URLs are fetched at runtime from the Zapp backend (channelInfoList).

var list = [
    { id: "das_erste", name: "Das Erste", color: "#001A4B", logo: "das_erste", logoBadge: false, region: "", streamUrl: "https://daserste-live.ard-mcdn.de/daserste/live/hls/de/master.m3u8" },
    { id: "zdf", name: "ZDF", color: "#FA7D19", logo: "zdf", logoBadge: true, region: "", streamUrl: "https://zdf-hls-15.akamaized.net/hls/live/2016498/de/high/master.m3u8" },
    { id: "arte", name: "ARTE", color: "#fa481c", logo: "arte", logoBadge: true, region: "", streamUrl: "https://artesimulcast.akamaized.net/hls/live/2030993/artelive_de/index.m3u8" },
    { id: "dreisat", name: "3sat", color: "#E40A22", logo: "3sat", logoBadge: false, region: "", streamUrl: "https://zdf-hls-18.akamaized.net/hls/live/2016501/dach/high/master.m3u8" },
    { id: "kika", name: "KiKA", color: "#015B63", logo: "kika", logoBadge: false, region: "", streamUrl: "https://kikageohls.akamaized.net/hls/live/2022693/livetvkika_de/master.m3u8" },
    { id: "phoenix", name: "phoenix", color: "#00687C", logo: "phoenix", logoBadge: false, region: "", streamUrl: "https://zdf-hls-19.akamaized.net/hls/live/2016502/de/high/master.m3u8" },
    { id: "tagesschau24", name: "tagesschau24", color: "#001A4B", logo: "tagesschau24", logoBadge: false, region: "", streamUrl: "http://tagesschau-lh.akamaihd.net/i/tagesschau_1@119231/master.m3u8" },
    { id: "ard_alpha", name: "ARD-alpha", color: "#262626", logo: "ard_alpha", logoBadge: false, region: "", streamUrl: "https://mcdn.br.de/br/fs/ard_alpha/hls/de/master.m3u8" },
    { id: "zdf_info", name: "ZDFinfo", color: "#FA7D19", logo: "zdf_info", logoBadge: true, region: "", streamUrl: "https://zdf-hls-17.akamaized.net/hls/live/2016500/de/high/master.m3u8" },
    { id: "zdf_neo", name: "ZDFneo", color: "#D1195C", logo: "zdf_neo", logoBadge: false, region: "", streamUrl: "https://zdf-hls-16.akamaized.net/hls/live/2016499/de/high/master.m3u8" },
    { id: "one", name: "ONE", color: "#D6004F", logo: "one", logoBadge: false, region: "", streamUrl: "https://mcdn.one.ard.de/ardone/hls/master.m3u8" },
    { id: "br_nord", name: "BR Nord", color: "#0079C1", logo: "br", logoBadge: false, region: "Nord", streamUrl: "https://mcdn.br.de/br/fs/bfs_nord/hls/de/master.m3u8" },
    { id: "br_sued", name: "BR Süd", color: "#0079C1", logo: "br", logoBadge: false, region: "Süd", streamUrl: "https://mcdn.br.de/br/fs/bfs_sued/hls/de/master.m3u8" },
    { id: "hr", name: "HR", color: "#007396", logo: "hr", logoBadge: false, region: "", streamUrl: "https://hrhls.akamaized.net/hls/live/2024525/hrhls/index.m3u8" },
    { id: "mdr_sachsen", name: "MDR Sachsen", color: "#0063AF", logo: "mdr", logoBadge: false, region: "Sachsen", streamUrl: "https://mdrtvsnhls.akamaized.net/hls/live/2016928/mdrtvsn/master.m3u8" },
    { id: "mdr_sachsen_anhalt", name: "MDR Sachsen-Anhalt", color: "#0063AF", logo: "mdr", logoBadge: false, region: "Sachsen-Anhalt", streamUrl: "https://mdrtvsahls.akamaized.net/hls/live/2016879/mdrtvsa/master.m3u8" },
    { id: "mdr_thueringen", name: "MDR Thüringen", color: "#0063AF", logo: "mdr", logoBadge: false, region: "Thüringen", streamUrl: "https://mdrtvthhls.akamaized.net/hls/live/2016880/mdrtvth/master.m3u8" },
    { id: "ndr_hh", name: "NDR Hamburg", color: "#173E7D", logo: "ndr", logoBadge: false, region: "Hamburg", streamUrl: "https://ndrfs-lh.akamaihd.net/i/ndrfs_hh@430231/master.m3u8" },
    { id: "ndr_mv", name: "NDR Mecklenburg-Vorpommern", color: "#173E7D", logo: "ndr", logoBadge: false, region: "Mecklenburg-Vorpommern", streamUrl: "https://ndrfs-lh.akamaihd.net/i/ndrfs_mv@430232/master.m3u8" },
    { id: "ndr_nds", name: "NDR Niedersachsen", color: "#173E7D", logo: "ndr", logoBadge: false, region: "Niedersachsen", streamUrl: "https://ndrfs-lh.akamaihd.net/i/ndrfs_nds@430233/master.m3u8" },
    { id: "ndr_sh", name: "NDR Schleswig-Holstein", color: "#173E7D", logo: "ndr", logoBadge: false, region: "Schleswig-Holstein", streamUrl: "https://ndrfs-lh.akamaihd.net/i/ndrfs_sh@430234/master.m3u8" },
    { id: "rbb_berlin", name: "rbb Fernsehen Berlin", color: "#E31818", logo: "rbb", logoBadge: false, region: "Berlin", streamUrl: "https://rbb-hls-berlin.akamaized.net/hls/live/2017824/rbb_berlin/index.m3u8" },
    { id: "rbb_brandenburg", name: "rbb Fernsehen Brandenburg", color: "#E31818", logo: "rbb", logoBadge: false, region: "Brandenburg", streamUrl: "https://rbb-hls-brandenburg.akamaized.net/hls/live/2017825/rbb_brandenburg/index.m3u8" },
    { id: "rb", name: "Radio Bremen", color: "#CC030C", logo: "rb", logoBadge: false, region: "", streamUrl: "https://rbhlslive.akamaized.net/hls/live/2020435/rbfs/master.m3u8" },
    { id: "sr", name: "SR", color: "#007796", logo: "sr", logoBadge: false, region: "", streamUrl: "https://srfs.akamaized.net/hls/live/689649/srfsgeo/master.m3u8" },
    { id: "swr_bw", name: "SWR Baden-Württemberg", color: "#1D0B40", logo: "swr", logoBadge: false, region: "Baden-Württemberg", streamUrl: "https://swrbwhls-i.akamaihd.net/hls/live/667638/swrbwd/master.m3u8" },
    { id: "swr_rp", name: "SWR Rheinland-Pfalz", color: "#1D0B40", logo: "swr", logoBadge: false, region: "Rheinland-Pfalz", streamUrl: "https://swrrphls-i.akamaihd.net/hls/live/667639/swrrpd/master.m3u8" },
    { id: "wdr", name: "WDR", color: "#00375A", logo: "wdr", logoBadge: false, region: "", streamUrl: "https://wdr-live.ard-mcdn.de/wdr/live/hls/de/master.m3u8" },
    { id: "parlamentsfernsehen_1", name: "Parlaments­fern­sehen Kanal 1", color: "#444444", logo: "parlamentsfernsehen", logoBadge: false, region: "Kanal 1", streamUrl: "https://cldf-hlsgw.r53.cdn.tv1.eu/1000153copo/hk1.m3u8" },
    { id: "parlamentsfernsehen_2", name: "Parlaments­fern­sehen Kanal 2", color: "#444444", logo: "parlamentsfernsehen", logoBadge: false, region: "Kanal 2", streamUrl: "https://cldf-hlsgw.r53.cdn.tv1.eu/1000153copo/hk2.m3u8" }
]
