// symbole_partition.js — mac_vk -> symbole de partition AZERTY
var map = {
  6:"w", 0:"q", 12:"a", 18:"&",
  7:"x", 1:"s", 13:"z", 19:"É",
  8:"c", 2:"d", 14:"e", 20:"\"",
  9:"v", 3:"f", 15:"r", 21:"'",
  11:"b", 5:"g", 17:"t", 23:"(",
  45:"n", 4:"h", 16:"y", 22:"§",
  46:",", 38:"j", 32:"u", 26:"È",
  43:";", 40:"k", 34:"i", 28:"!",
  47:":", 37:"l", 31:"o", 25:"Ç",
  44:"=", 41:"m", 35:"p", 29:"À",
  39:"Ù"
};

function msg_int(v) {
  if (map.hasOwnProperty(v)) {
    outlet(0, map[v]);
  } else {
    outlet(0, "?");
  }
}
