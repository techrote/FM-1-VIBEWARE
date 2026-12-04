/* Local UI coalescer: at most two unacknowledged gesture commands.
 * Discrete events keep the existing FIFO. Clear queued gestures before a
 * preset or explicit preparation, and reset everything on session teardown. */
class GestureQueue {
  constructor(){this.reset();}
  reset(){this.latest=new Map();this.flight=new Map();this.ids=new Map();}
  clear(){this.latest.clear();}
  offer(kind,args){if(kind!=='xy'&&kind!=='bridge')throw Error('gesture kind');this.latest.set(kind,args.slice());}
  pump(send){for(const [kind,args] of this.latest){if(this.flight.has(kind))continue;const id=send(args);if(id===null)continue;this.latest.delete(kind);this.flight.set(kind,id);this.ids.set(id,kind);}}
  ack(id){if(!this.ids.has(id))return;const kind=this.ids.get(id);this.ids.delete(id);this.flight.delete(kind);}
}
